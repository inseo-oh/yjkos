// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include <kernel/core.h>
#include <kernel/hal.h>
#include <kernel/mem/pmm.h>
#include <kernel/mem/vmm.h>
#include <kernel/mem/vmm.h>
#include <kernel/msg.h>
#include <kernel/phys.h>
#include <kernel/result.h>
#include <toolbox/heap.h>
#include <toolbox/heap.h>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.h>
#include <toolbox/base.h>
#include <toolbox/bitmap.h>
#include <toolbox/util.h>

static MSG msg = {.prefix_ = "vmm"};

static VMM_ADDRSPACE *s_kernel_addrspace;
static VMM_ADDRSPACE *s_current_user_addrspace; // Non-owning reference

static bool is_vmm_no_phys(PHYS_PTR phys_ptr) {
    return phys_ptr.phys_addr == VMM_OBJ_NO_PHYS.phys_addr;
}
void vmm_obj_init(VMM_OBJ *self) {
    *self = (VMM_OBJ){0};
}
void vmm_obj_init_with_args(VMM_OBJ *self, PHYS_PTR phys_base, VMM_ADDRSPACE *addrspace, void *virt_base, long size_bytes, VMM_MAP_FLAGS flags) {
    self->phys_base = phys_base;
    self->addrspace = addrspace;
    self->virt_base = virt_base;
    self->size_bytes = size_bytes;
    self->map_flags = flags;
}
void vmm_addrspace_init(VMM_ADDRSPACE *self) {
    self->hal_addrspace = NULL;
    self->avail_objs.data = NULL; self->avail_objs.len = 0; self->avail_objs.capacity = 0;
    self->allocated_objs.data = NULL; self->allocated_objs.len = 0; self->allocated_objs.capacity = 0;
    self->uncommitted_objs.data = NULL; self->uncommitted_objs.len = 0; self->uncommitted_objs.capacity = 0;
    self->is_user = false;
}
RESULT vmm_obj_shrink_at_start(VMM_OBJ *self, long bytes_to_remove) {
    long size_diff = self->size_bytes - bytes_to_remove;
    if (size_diff < 0) {
        return RESULT_ERR_NOT_ENOUGH_MEM;
    }
    self->virt_base = (void *)((uintptr_t)self->virt_base + bytes_to_remove);
    self->size_bytes = size_diff;
    return RESULT_OK;
}
RESULT vmm_obj_set_inclusive_end_addr(VMM_OBJ *self, void *inclusive_end_addr) {
    uintptr_t end_exclusive = (uintptr_t)inclusive_end_addr + 1;
    long new_size_bytes = end_exclusive - ((uintptr_t)self->virt_base);
    if (new_size_bytes == 0) {
        return RESULT_ERR_NOT_ENOUGH_MEM;
    }
    self->size_bytes = new_size_bytes;
    return RESULT_OK;
}

static RESULT create_uncommitted_obj(VMM_UNCOMMITTED_OBJ *obj_out, VMM_OBJ *obj, long page_count) {
    long word_count = bitmap_needed_word_count(page_count);
    BITMAP_WORD *bitmap_data = (BITMAP_WORD *)heap_malloc(sizeof(BITMAP_WORD) * (size_t)word_count);
    if (bitmap_data == NULL) {
        return RESULT_ERR_NOT_ENOUGH_MEM;
    }
    BITMAP bitmap = {bitmap_data, word_count};
    bitmap_set_bits(&(bitmap), 0, page_count);
    obj_out->virt_obj = obj;
    obj_out->bitmap = bitmap;
    return RESULT_OK;
}
static void free_uncommitted_obj_bitmap(VMM_UNCOMMITTED_OBJ *uncommitted_obj) {
    if (uncommitted_obj != NULL) {
        heap_free(uncommitted_obj->bitmap.words);
        uncommitted_obj->bitmap.words = NULL;
        uncommitted_obj->bitmap.words_len = 0;
    }
}

bool vmm_uncommitted_obj_is_page_uncommitted(VMM_UNCOMMITTED_OBJ const *self, long page_idx) {
    return bitmap_is_bit_set(&self->bitmap, page_idx);
}
void vmm_uncommitted_obj_mark_page_committed(VMM_UNCOMMITTED_OBJ *self, long page_idx) {
    bitmap_clear_bit(&self->bitmap, page_idx);
}
bool vmm_uncommitted_obj_has_uncommitted_pages(VMM_UNCOMMITTED_OBJ const *self) {
    return bitmap_find_first_set_bit(&self->bitmap, 0) != bitmap_not_found;
}
long vmm_uncommitted_obj_uncommitted_count(VMM_UNCOMMITTED_OBJ const *self) {
    long count = 0;
    for (long i = 0; i < self->virt_obj->size_bytes / hal_mmu_page_size; i++) {
        if (vmm_uncommitted_obj_is_page_uncommitted(self, i)) {
            count++;
        }
    }
    return count;
}

void vmm_addrspace_destroy(VMM_ADDRSPACE *self) {
    while (0 < self->allocated_objs.len) {
        vmm_obj_release(self->allocated_objs.data[0]);
    }
    if (self->hal_addrspace != NULL) {
        hal_mmu_delete_addrspace(self->hal_addrspace);
    }
}

RESULT vmm_addrspace_create(VMM_ADDRSPACE **addrspace_out, void *virt_base, long size_bytes, bool is_user) {
    HAL_ADDRSPACE *hal_addrspace = NULL;
    VMM_ADDRSPACE *addrspace = NULL;
    VMM_OBJ *obj = NULL;
    RESULT res = hal_mmu_create_addrspace(&hal_addrspace, virt_base, size_bytes / hal_mmu_page_size, is_user);
    if (res != RESULT_OK) {
        goto out;
    }
    addrspace = heap_malloc(sizeof(VMM_ADDRSPACE));
    if (addrspace == NULL) {
        res = RESULT_ERR_NOT_ENOUGH_MEM;
        goto out;
    }
    vmm_addrspace_init(addrspace);
    addrspace->hal_addrspace = hal_addrspace;
    hal_addrspace = NULL;
    addrspace->is_user = is_user;
    obj = heap_malloc(sizeof(VMM_OBJ));
    if (obj == NULL) {
        res = RESULT_ERR_NOT_ENOUGH_MEM;
        goto out;
    }
    vmm_obj_init_with_args(obj, (PHYS_PTR){.phys_addr = 0}, addrspace, virt_base, size_bytes, VMM_MAP_FLAG_NONE);
    res = vmm_addrspace_add_avail_obj(addrspace, obj);
    heap_free(obj);
    obj = NULL;
    if (res != RESULT_OK) {
        goto out;
    }
    *addrspace_out = addrspace;
    res = RESULT_OK;
out:
    if (res != RESULT_OK) {
        heap_free(obj);
        if (hal_addrspace != NULL) {
            hal_mmu_delete_addrspace(hal_addrspace);
        }
        heap_free(addrspace);
    }
    return res;
}
void vmm_addrspace_snapshot_current_page_tables(VMM_ADDRSPACE *self) {
    hal_mmu_snapshot_current_to_addrspace(self->hal_addrspace);
}
void vmm_addrspace_load_page_tables(VMM_ADDRSPACE const *self) {
    enter_critical_section();
    hal_mmu_load_from_addrspace(self->hal_addrspace);
    leave_critical_section();
}
RESULT vmm_addrspace_take_avail_obj(VMM_ADDRSPACE *self, VMM_OBJ **obj_out, VMM_OBJ *obj) {
    VMM_OBJ *new_obj = heap_malloc(sizeof(VMM_OBJ));
    if (new_obj == NULL) {
        return RESULT_ERR_NOT_ENOUGH_MEM;
    }
    *new_obj = *obj;
    *obj_out = new_obj;
    vector_remove_by_item(&(self->avail_objs), obj);
    return RESULT_OK;
}
RESULT vmm_addrspace_take_avail_obj_with_min_size(VMM_ADDRSPACE *self, VMM_OBJ **obj_out, long page_count) {
    assert(0 < page_count);
    for (long i = 0; i < self->avail_objs.len; i++) {
        VMM_OBJ *avail_obj = &self->avail_objs.data[i];
        long avail_obj_page_count = size_to_blocks(avail_obj->size_bytes, hal_mmu_page_size);
        if (page_count <= avail_obj_page_count) {
            return vmm_addrspace_take_avail_obj(self, obj_out, avail_obj);
        }
    }
    return RESULT_ERR_NOT_ENOUGH_MEM;
}
RESULT vmm_addrspace_take_avail_obj_containing_range(VMM_ADDRSPACE *self, VMM_OBJ **obj_out, uintptr_t start_addr, uintptr_t end_addr) {
    for (long i = 0; i < self->avail_objs.len; i++) {
        VMM_OBJ *avail_obj = &self->avail_objs.data[i];
        uintptr_t obj_start_addr = (uintptr_t)avail_obj->virt_base;
        uintptr_t obj_end_addr = (uintptr_t)avail_obj->virt_base + avail_obj->size_bytes - 1;
        if ((obj_start_addr <= start_addr) && (start_addr <= obj_end_addr) && (obj_start_addr <= end_addr) && (end_addr <= obj_end_addr)) {
            return vmm_addrspace_take_avail_obj(self, obj_out, avail_obj);
        }
    }
    return RESULT_ERR_NOT_ENOUGH_MEM;
}
RESULT vmm_addrspace_add_avail_obj(VMM_ADDRSPACE *self, VMM_OBJ *obj) {
    uintptr_t new_start = (uintptr_t)obj->virt_base;
    long new_size = (uintptr_t)obj->size_bytes;
    assert(0 < new_size);
    assert(is_aligned(new_size, hal_mmu_page_size));
    uintptr_t new_end = new_start + new_size - 1;

    // Verify that it doesn't overlap with existing objects, and find sorted position to insert to.
    long insert_pos = self->avail_objs.len;
    for (long i = 0; i < self->avail_objs.len; i++) {
        VMM_OBJ *old_obj = &self->avail_objs.data[i];
        uintptr_t old_start = (uintptr_t)old_obj->virt_base;
        uintptr_t old_end = old_start + old_obj->size_bytes - 1;
        assert(new_end < old_start || old_end < new_start);
        if (insert_pos == self->avail_objs.len && new_start < old_start) {
            insert_pos = i;
        }
    }
    return vector_insert(&(self->avail_objs), obj, insert_pos);
}
void vmm_addrspace_remove_avail_obj_at(VMM_ADDRSPACE *self, void *virt_base) {
    for (long i = 0; i < self->avail_objs.len; i++) {
        if (self->avail_objs.data[i].virt_base == virt_base) {
            vector_remove_by_idx(&(self->avail_objs), i);
            return;
        }
    }
    assert(!"available object was not found");
}
VMM_UNCOMMITTED_OBJ *vmm_addrspace_find_uncommitted_obj_containing(VMM_ADDRSPACE *self, uintptr_t virt_addr) {
    uintptr_t page_base = align_down(virt_addr, hal_mmu_page_size);
    for (long i = 0; i < self->uncommitted_objs.len; i++) {
        VMM_UNCOMMITTED_OBJ *uncommitted_obj = &self->uncommitted_objs.data[i];
        uintptr_t uncommitted_obj_start = (uintptr_t)uncommitted_obj->virt_obj->virt_base;
        uintptr_t uncommitted_obj_end = uncommitted_obj_start + uncommitted_obj->virt_obj->size_bytes - 1;
        if ((uncommitted_obj_start <= page_base) && (page_base <= uncommitted_obj_end)) {
            return uncommitted_obj;
        }
    }
    return NULL;
}

//==========================================================================*===

VMM_ADDRSPACE *vmm_kernel_addrspace(void) {
    enter_critical_section();
    if (s_kernel_addrspace == NULL) {
        void *kernel_start = hal_mmu_kernel_vm_start();
        long kernel_size = (uintptr_t)hal_mmu_kernel_vm_end() - (uintptr_t)kernel_start + 1;
        VMM_ADDRSPACE *as;
        assert(vmm_addrspace_create(&as, kernel_start, kernel_size, false) == RESULT_OK);
        s_kernel_addrspace = as;
    }
    leave_critical_section();
    return s_kernel_addrspace;
}
VMM_ADDRSPACE *vmm_current_user_addrspace(void) {
    return s_current_user_addrspace;
}
void vmm_switch_to_user_addrspace(VMM_ADDRSPACE *addrspace) {
    enter_critical_section();
    if (s_current_user_addrspace != NULL) {
        vmm_addrspace_snapshot_current_page_tables(s_current_user_addrspace);
    }
    vmm_addrspace_load_page_tables(addrspace);
    s_current_user_addrspace = addrspace;
    leave_critical_section();
}
VMM_ADDRSPACE *vmm_addrspace_containing(void *virt_addr) {
    VMM_ADDRSPACE *res;
    enter_critical_section();
    if (((uintptr_t)hal_mmu_kernel_vm_start() <= (uintptr_t)virt_addr) && ((uintptr_t)virt_addr <= (uintptr_t)hal_mmu_kernel_vm_end())) {
        // Kernel VM
        res = vmm_kernel_addrspace();
    } else if ((uintptr_t)virt_addr < (uintptr_t)hal_mmu_kernel_space_base()) {
        // Userspace address
        res = s_current_user_addrspace;
    } else {
        // Kernel image, scratch page, etc...
        res = NULL;
    }
    leave_critical_section();
    return res;
}
void *vmm_map_unaligned_phys_range(PHYS_PTR phys_base, long size) {
    VMM_OBJ *obj;
    void *ptr = vmm_addrspace_map_unaligned(vmm_kernel_addrspace(),
        &obj,
        phys_base,
        size,
        VMM_MAP_FLAG_WRITE);
    assert(ptr != NULL);
    return ptr;
}
RESULT vmm_addrspace_alloc_obj(VMM_ADDRSPACE *self, VMM_OBJ **obj_out, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags) {
    enter_critical_section();
    RESULT res;
    assert(0 < size);
    long page_count = size_to_blocks(size, hal_mmu_page_size);
    long new_size = page_count * hal_mmu_page_size;
    if (!is_vmm_no_phys(phys_base)) {
        assert(phys_base.phys_addr % hal_mmu_page_size == 0);
    }
    VMM_OBJ *new_obj = NULL;
    VMM_OBJ *old_obj = NULL;
    VMM_UNCOMMITTED_OBJ uncommitted_obj = {};
    VMM_OBJ orig_obj_copy;

    new_obj = heap_malloc(sizeof(VMM_OBJ));
    if (new_obj == NULL) {
        res = RESULT_ERR_NOT_ENOUGH_MEM;
        goto out;
    }
    vmm_obj_init_with_args(new_obj, phys_base, self, NULL, 0, flags);
    res = create_uncommitted_obj(&uncommitted_obj, new_obj, page_count);
    if (res != RESULT_OK) {
        goto out;
    }
    res = vmm_addrspace_take_avail_obj_with_min_size(self, &old_obj, page_count);
    if (res != RESULT_OK) {
        goto out;
    }
    orig_obj_copy = *old_obj;
    new_obj->virt_base = old_obj->virt_base;
    new_obj->size_bytes = new_size;
    // Try to shrink the existing object.
    res = vmm_obj_shrink_at_start(old_obj, new_size);
    if (res != RESULT_OK) {
        *old_obj = orig_obj_copy;
        vmm_addrspace_add_avail_obj(self, old_obj);
        goto out;
    }
    if (old_obj->size_bytes != 0) {
        // If we can(and resulting size is non-zero), add it back to list (otherwise we drop this object).
        res = vmm_addrspace_add_avail_obj(self, old_obj);
        if (res != RESULT_OK) {
            *old_obj = orig_obj_copy;
            vmm_addrspace_add_avail_obj(self, old_obj);
            goto out;
        }
    }
    res = vector_push(&(self->uncommitted_objs), &uncommitted_obj);
    if (res != RESULT_OK) {
        if (old_obj->size_bytes != 0) {
            vmm_addrspace_remove_avail_obj_at(self, old_obj->virt_base);
        }
        *old_obj = orig_obj_copy;
        vmm_addrspace_add_avail_obj(self, old_obj);
        goto out;
    }
    res = vector_push(&(self->allocated_objs), &new_obj);
    if (res != RESULT_OK) {
        vector_pop(&(self->uncommitted_objs));
        if (old_obj->size_bytes != 0) {
            vmm_addrspace_remove_avail_obj_at(self, old_obj->virt_base);
        }
        *old_obj = orig_obj_copy;
        vmm_addrspace_add_avail_obj(self, old_obj);
        goto out;
    }
    res = RESULT_OK;
out:
    heap_free(old_obj);
    if (res != RESULT_OK) {
        heap_free(new_obj);
        free_uncommitted_obj_bitmap(&uncommitted_obj);
    } else {
        *obj_out = new_obj;
    }
    leave_critical_section();
    return res;
}
RESULT vmm_addrspace_alloc_obj_at(VMM_ADDRSPACE *self, VMM_OBJ **obj_out, void *virt_base, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags) {
    enter_critical_section();
    RESULT res;
    assert(0 < size);
    long page_count = size_to_blocks(size, hal_mmu_page_size);
    long new_size = page_count * hal_mmu_page_size;
    if (!is_vmm_no_phys(phys_base)) {
        assert(phys_base.phys_addr % hal_mmu_page_size == 0);
    }
    assert(is_aligned((uintptr_t)virt_base, hal_mmu_page_size));
    uintptr_t end_addr = (uintptr_t)virt_base + new_size - 1;
    VMM_OBJ *new_obj = NULL, *right_remainder_obj = NULL;
    VMM_OBJ *first_remainder_obj = NULL;
    VMM_UNCOMMITTED_OBJ uncommitted_obj = {};
    VMM_OBJ orig_obj_copy;
    uintptr_t old_end = 0;
    uintptr_t old_start = 0;
    bool has_left_remainder = false;
    bool has_right_remainder = false;

    new_obj = heap_malloc(sizeof(VMM_OBJ));
    if (new_obj == NULL) {
        res = RESULT_ERR_NOT_ENOUGH_MEM;
        goto out;
    }
    vmm_obj_init_with_args(new_obj, phys_base, self, NULL, 0, flags);
    right_remainder_obj = heap_malloc(sizeof(VMM_OBJ));
    if (right_remainder_obj == NULL) {
        res = RESULT_ERR_NOT_ENOUGH_MEM;
        goto out;
    }
    vmm_obj_init_with_args(right_remainder_obj, phys_base, self, NULL, 0, flags);
    res = create_uncommitted_obj(&uncommitted_obj, new_obj, page_count);
    if (res != RESULT_OK) {
        goto out;
    }
    res = vmm_addrspace_take_avail_obj_containing_range(self, &first_remainder_obj, (uintptr_t)virt_base, end_addr);
    if (res != RESULT_OK) {
        goto out;
    }
    orig_obj_copy = *first_remainder_obj;
    old_end = (uintptr_t)orig_obj_copy.virt_base + orig_obj_copy.size_bytes - 1;
    old_start = (uintptr_t)orig_obj_copy.virt_base;
    new_obj->virt_base = virt_base;
    new_obj->size_bytes = new_size;

    has_left_remainder = old_start < (uintptr_t)virt_base;
    has_right_remainder = end_addr < old_end;
    if (has_left_remainder) {
        first_remainder_obj->virt_base = orig_obj_copy.virt_base;
        res = vmm_obj_set_inclusive_end_addr(first_remainder_obj, (void *)((uintptr_t)virt_base - 1));
        assert(res == RESULT_OK);
    }
    if (has_left_remainder && has_right_remainder) {
        right_remainder_obj->virt_base = (void *)(end_addr + 1);
        right_remainder_obj->map_flags = orig_obj_copy.map_flags;
        res = vmm_obj_set_inclusive_end_addr(right_remainder_obj, (void *)old_end);
        assert(res == RESULT_OK);
    } else if (has_right_remainder) {
        first_remainder_obj->virt_base = (void *)(end_addr + 1);
        res = vmm_obj_set_inclusive_end_addr(first_remainder_obj, (void *)old_end);
        assert(res == RESULT_OK);
    }
    if (has_left_remainder || has_right_remainder) {
        res = vmm_addrspace_add_avail_obj(self, first_remainder_obj);
        if (res != RESULT_OK) {
            *first_remainder_obj = orig_obj_copy;
            vmm_addrspace_add_avail_obj(self, first_remainder_obj);
            goto out;
        }
    }
    if (has_left_remainder && has_right_remainder) {
        res = vmm_addrspace_add_avail_obj(self, right_remainder_obj);
        if (res != RESULT_OK) {
            vmm_addrspace_remove_avail_obj_at(self, first_remainder_obj->virt_base);
            *first_remainder_obj = orig_obj_copy;
            vmm_addrspace_add_avail_obj(self, first_remainder_obj);
            goto out;
        }
    }
    res = vector_push(&(self->uncommitted_objs), &uncommitted_obj);
    if (res != RESULT_OK) {
        if (has_left_remainder || has_right_remainder) {
            vmm_addrspace_remove_avail_obj_at(self, first_remainder_obj->virt_base);
        }
        if (has_left_remainder && has_right_remainder) {
            vmm_addrspace_remove_avail_obj_at(self, right_remainder_obj->virt_base);
        }
        *first_remainder_obj = orig_obj_copy;
        vmm_addrspace_add_avail_obj(self, first_remainder_obj);
        goto out;
    }
    res = vector_push(&(self->allocated_objs), &new_obj);
    if (res != RESULT_OK) {
        vector_pop(&(self->uncommitted_objs));
        if (has_left_remainder || has_right_remainder) {
            vmm_addrspace_remove_avail_obj_at(self, first_remainder_obj->virt_base);
        }
        if (has_left_remainder && has_right_remainder) {
            vmm_addrspace_remove_avail_obj_at(self, right_remainder_obj->virt_base);
        }
        *first_remainder_obj = orig_obj_copy;
        vmm_addrspace_add_avail_obj(self, first_remainder_obj);
        goto out;
    }
    res = RESULT_OK;
out:
    heap_free(first_remainder_obj);
    heap_free(right_remainder_obj);
    if (res != RESULT_OK) {
        heap_free(new_obj);
        free_uncommitted_obj_bitmap(&uncommitted_obj);
    } else {
        *obj_out = new_obj;
    }
    leave_critical_section();
    return res;
}
void vmm_obj_release(VMM_OBJ *self) {
    enter_critical_section();
    VMM_UNCOMMITTED_OBJ *uncommitted_obj = vmm_addrspace_find_uncommitted_obj_containing(self->addrspace, (uintptr_t)self->virt_base);

    VMM_ADDRSPACE *old_addrspace = s_current_user_addrspace;
    bool switched_addrspace = false;
    long page_count = self->size_bytes / hal_mmu_page_size;
    for (long page_idx = 0; page_idx < page_count; page_idx++) {
        if (uncommitted_obj != NULL && vmm_uncommitted_obj_is_page_uncommitted(uncommitted_obj, page_idx)) {
            continue;
        }
        if (old_addrspace == NULL) {
            old_addrspace = vmm_kernel_addrspace();
        }
        if (!switched_addrspace && self->addrspace != old_addrspace) {
            vmm_switch_to_user_addrspace(self->addrspace);
            switched_addrspace = true;
        }

        void *virt_page_addr = (void *)((uintptr_t)self->virt_base + (page_idx * hal_mmu_page_size));
        PHYS_PTR phys_ptr = (PHYS_PTR){.phys_addr = 0};
        RESULT res = hal_mmu_virt_to_phys(&phys_ptr, virt_page_addr);
        assert(res == RESULT_OK);
        res = hal_mmu_unmap(virt_page_addr, 1);
        assert(res == RESULT_OK);
        if (is_vmm_no_phys(self->phys_base)) {
            PMM_ALLOCATED_PAGE_INFO page_alloc = {.phys_base = phys_ptr, .page_count = 1};
            pmm_allocated_page_info_release(&page_alloc);
        }
    }
    if (uncommitted_obj != NULL) {
        free_uncommitted_obj_bitmap(uncommitted_obj);
        vector_remove_by_item(&(self->addrspace->uncommitted_objs), uncommitted_obj);
    }
    if (switched_addrspace) {
        vmm_switch_to_user_addrspace(old_addrspace);
    }
    // Return object back to the tree
    vmm_addrspace_add_avail_obj(self->addrspace, self);
    bool found_obj = false;
    for (long i = 0; i < self->addrspace->allocated_objs.len; i++) {
        if (self->addrspace->allocated_objs.data[i] == self) {
            vector_remove_by_idx(&(self->addrspace->allocated_objs), i);
            found_obj = true;
            break;
        }
    }
    assert(found_obj);
    heap_free(self);
    leave_critical_section();
}
RESULT vmm_addrspace_alloc_at(VMM_ADDRSPACE *self, VMM_OBJ **obj_out, void *virt_base, long size, VMM_MAP_FLAGS flags) {
    return vmm_addrspace_alloc_obj_at(self, obj_out, virt_base, VMM_OBJ_NO_PHYS, size, flags);
}
RESULT vmm_addrspace_alloc(VMM_ADDRSPACE *self, VMM_OBJ **obj_out, long size, VMM_MAP_FLAGS flags) {
    return vmm_addrspace_alloc_obj(self, obj_out, VMM_OBJ_NO_PHYS, size, flags);
}
RESULT vmm_addrspace_map(VMM_ADDRSPACE *self, VMM_OBJ **obj_out, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags) {
    return vmm_addrspace_alloc_obj(self, obj_out, phys_base, size, flags);
}
RESULT vmm_addrspace_map_at(VMM_ADDRSPACE *self, VMM_OBJ **obj_out, void *virt_base, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags) {
    return vmm_addrspace_alloc_obj_at(self, obj_out, virt_base, phys_base, size, flags);
}
void *vmm_addrspace_map_unaligned(VMM_ADDRSPACE *self, VMM_OBJ **obj_out, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags) {
    uintptr_t offset = (uintptr_t)phys_base.phys_addr % hal_mmu_page_size;
    PHYS_PTR page_base = (PHYS_PTR){.phys_addr = phys_base.phys_addr - offset};
    long actual_size = size + offset;

    RESULT res = vmm_addrspace_map(self, obj_out, page_base, actual_size, flags);
    if (res != RESULT_OK) {
        return NULL;
    }
    return (void *)((uintptr_t)(*obj_out)->virt_base + offset);
}
void *vmm_addrspace_map_unaligned_at(VMM_ADDRSPACE *self, VMM_OBJ **obj_out, void *virt_base, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags) {
    uintptr_t offset = (uintptr_t)phys_base.phys_addr % hal_mmu_page_size;
    PHYS_PTR page_base = (PHYS_PTR){.phys_addr = phys_base.phys_addr - offset};
    long actual_size = size + offset;

    RESULT res = vmm_addrspace_map_at(self, obj_out, virt_base, page_base, actual_size, flags);
    if (res != RESULT_OK) {
        return NULL;
    }
    return (void *)((uintptr_t)(*obj_out)->virt_base + offset);
}

static void real_page_fault(HAL_TRAP_FRAME *frame) {
    hal_stacktrace_for_trap_frame(frame);
    panic("fatal memory access fault");
}
static void page_not_present(HAL_TRAP_FRAME *frame, bool was_write, void *faulting_virt_addr) {
    msg(
        "NON-PRESENT PAGE: attempted to %s on page at %#08lx",
        was_write ? "write" : "read",
        (unsigned long)faulting_virt_addr);
    real_page_fault(frame);
}
void vmm_page_fault(void *faulting_virt_addr, bool was_present, bool was_write, bool was_user, HAL_TRAP_FRAME *frame) {
    PHYS_PTR translated_unused = (PHYS_PTR){.phys_addr = 0};
    void *page_base = (void *)align_down((uintptr_t)faulting_virt_addr, hal_mmu_page_size);
    // Is it valid address? ================================================
    if (hal_mmu_check_access_and_translate(
            &translated_unused,
            faulting_virt_addr,
            (was_write ? VMM_MAP_FLAG_WRITE : VMM_MAP_FLAG_NONE) | (was_user ? VMM_MAP_FLAG_USER : VMM_MAP_FLAG_NONE)) == RESULT_OK) {
        // It's a valid access, but TLB was out of sync.
        hal_cpu_flush_tlb();
        return;
    }
    if (was_present) {
        msg("ACCESS VIOLATION: attempted to %s on page at %#08lx\n",
            was_write ? "write" : "read",
            (unsigned long)faulting_virt_addr);
        real_page_fault(frame);
        return;
    }
    if (page_base == NULL) {
        msg("NULL DEREFERENCE: attempted to %s on page at %#08lx\n",
            was_write ? "write" : "read",
            (unsigned long)faulting_virt_addr);
        real_page_fault(frame);
        return;
    }

    // See if it's an uncommitted object ===================================
    VMM_ADDRSPACE *addrspace = vmm_addrspace_containing(page_base);
    if (addrspace == NULL) {
        // We don't know what this address is.
        page_not_present(frame, was_write, faulting_virt_addr);
        return;
    };

    VMM_UNCOMMITTED_OBJ *uncommitted_obj = vmm_addrspace_find_uncommitted_obj_containing(addrspace, (uintptr_t)faulting_virt_addr);
    if (uncommitted_obj == NULL) {
        // Not part of an uncommitted object.
        page_not_present(frame, was_write, faulting_virt_addr);
        return;
    }
    long page_idx = ((uintptr_t)page_base - (uintptr_t)uncommitted_obj->virt_obj->virt_base) / hal_mmu_page_size;
    // It is an uncommitted object =========================================
    assert(vmm_uncommitted_obj_is_page_uncommitted(uncommitted_obj, page_idx));
    PHYS_PTR phys_ptr = (PHYS_PTR){.phys_addr = 0};
    bool allocated_phys = false;
    if (!is_vmm_no_phys(uncommitted_obj->virt_obj->phys_base)) {
        phys_ptr.phys_addr = uncommitted_obj->virt_obj->phys_base.phys_addr + (page_idx * hal_mmu_page_size);
    } else {
        PMM_ALLOCATED_PAGE_INFO alloc_info = {0};
        RESULT res = pmm_alloc(&alloc_info, 1);
        if (res != RESULT_OK) {
            msg("Out of memory: unable to commit page at %#08lx (%s)", (unsigned long)page_base, strerror(res));
            real_page_fault(frame);
            return;
        }
        phys_ptr = alloc_info.phys_base;
        allocated_phys = true;
    };
    RESULT res = hal_mmu_map(page_base, phys_ptr, 1, uncommitted_obj->virt_obj->map_flags | (uncommitted_obj->virt_obj->addrspace->is_user ? VMM_MAP_FLAG_USER : VMM_MAP_FLAG_NONE));
    if (res != RESULT_OK) {
        if (allocated_phys) {
            PMM_ALLOCATED_PAGE_INFO alloc_info = {.phys_base = phys_ptr, .page_count = 1};
            pmm_allocated_page_info_release(&alloc_info);
        }
        msg("Unable to map page at %#08lx (%s)", (unsigned long)page_base, strerror(res));
        real_page_fault(frame);
        return;
    }
    vmm_uncommitted_obj_mark_page_committed(uncommitted_obj, page_idx);
    bool has_uncommitted = vmm_uncommitted_obj_has_uncommitted_pages(uncommitted_obj);
    if (!has_uncommitted) {
        VMM_ADDRSPACE *addrspace = uncommitted_obj->virt_obj->addrspace;
        free_uncommitted_obj_bitmap(uncommitted_obj);
        vector_remove_by_item(&(addrspace->uncommitted_objs), uncommitted_obj);
    }
}
void vmm_show(void) {
    VMM_ADDRSPACE *kas = vmm_kernel_addrspace();
    printf("# Virtual memory information (Kernel address space)\n");
    printf("\n");
    printf("1. Unallocated virtual memory regions\n");
    printf("| OBJECT     | BASE       | SIZE       | PAGES   |\n");
    printf("+------------+------------+------------+---------+\n");
    for (long i = 0; i < kas->avail_objs.len; i++) {
        VMM_OBJ *obj = &kas->avail_objs.data[i];
        printf(
            "| %#10lx | %#10lx | %7ldKiB | %7ld |\n",
            (long)obj,
            (long)obj->virt_base,
            (obj->size_bytes) / 1024,
            (obj->size_bytes / hal_mmu_page_size));
    }
    printf("\n");
    printf("2. Allocated virtual memory regions\n");
    printf("| OBJECT     | PHYS-BASE  | VIRT-BASE  | SIZE       | PAGES   | FLAGS |\n");
    printf("+------------+------------+------------+------------+---------+-------+\n");
    for (long i = 0; i < kas->allocated_objs.len; i++) {
        VMM_OBJ *obj = kas->allocated_objs.data[i];
        printf("| %#10lx ", (long)obj);
        if (obj->phys_base.phys_addr != VMM_OBJ_NO_PHYS.phys_addr) {
            printf("| %#10lx ", (long)obj->phys_base.phys_addr);
        } else {
            printf("| N/A        ");
        }
        printf(
            "| %#10lx | %7ldKiB | %7ld | ",
            (long)obj->virt_base,
            obj->size_bytes / 1024,
            (obj->size_bytes / hal_mmu_page_size));
        printf("%s", obj->map_flags & VMM_MAP_FLAG_WRITE ? "W" : "-");
        printf("    |\n");
    }
    printf("\n");
    printf("3. Uncommited virtual memory regions\n");
    printf("| PHYS-BASE  | VIRT-BASE  | SIZE       | PAGES   | UNCOMMITED PAGES    | FLAGS |\n");
    printf("+------------+------------+------------+---------+---------------------+-------+\n");
    for (long i = 0; i < kas->uncommitted_objs.len; i++) {
        VMM_UNCOMMITTED_OBJ *uncommitted_obj = &kas->uncommitted_objs.data[i];
        VMM_OBJ *obj = uncommitted_obj->virt_obj;
        long uncommitted_count = vmm_uncommitted_obj_uncommitted_count(uncommitted_obj);
        if (obj->phys_base.phys_addr != VMM_OBJ_NO_PHYS.phys_addr) {
            printf("| %#10lx ", (long)obj->phys_base.phys_addr);
        } else {
            printf("| N/A        ");
        }
        printf(
            "| %#10lx | %7ldKiB | %7ld | %7ld(%7ldKiB) | ",
            (long)obj->virt_base,
            obj->size_bytes / 1024,
            (obj->size_bytes / hal_mmu_page_size),
            uncommitted_count,
            (uncommitted_count * hal_mmu_page_size) / 1024);
        printf("%s", obj->map_flags & VMM_MAP_FLAG_WRITE ? "W" : "-");
        printf("    |\n");
    }
    printf("\n");
    printf("FLAGS: W=Write\n");
}

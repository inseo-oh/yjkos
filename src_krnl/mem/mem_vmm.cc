/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <kernel/hal.hh>
#include <kernel/kernel.hh>
#include <kernel/lib.hh>
#include <kernel/mem.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox.hh>

static bool is_vmm_no_phys(PHYS_PTR ptr) {
    return ptr.addr == VMM_OBJECT_NO_PHYS.addr;
}
static RESULT create_object(VMM_OBJECT **object_out, PHYS_PTR phys_base, VMM_ADDRSPACE *addrspace, void *start, long size, VMM_MAP_FLAGS flags) {
    VMM_OBJECT *object = static_cast<VMM_OBJECT *>(kmalloc(sizeof(*object)));
    if (object == NULL) {
        return RESULT_ERR_NOT_ENOUGH_MEMORY;
    }
    object->phys_base = phys_base;
    object->addrspace = addrspace;
    object->base = start;
    object->size = size;
    object->flags = flags;
    *object_out = object;
    return RESULT_OK;
}
static void delete_object(VMM_OBJECT *object) {
    kfree(object);
}

static RESULT shrink_at_object_start(VMM_OBJECT *object, long size) {
    long size_diff = object->size - size;
    if (size_diff < 0) {
        return RESULT_ERR_NOT_ENOUGH_MEMORY;
    }
    object->base = (void *)((uintptr_t)object->base + size);
    object->size = size_diff;
    return RESULT_OK;
}
static RESULT set_object_end(VMM_OBJECT *object, void *ptr) {
    uintptr_t end_exclusive = (uintptr_t)ptr + 1;
    long size = end_exclusive - ((uintptr_t)object->base);
    if (size == 0) {
        return RESULT_ERR_NOT_ENOUGH_MEMORY;
    }
    object->size = size;
    return RESULT_OK;
}

static RESULT create_uncommitted_object(UNCOMMITTED_OBJECT **object_out, VMM_OBJECT *object, long page_count) {
    long word_count = tb_bitmap_needed_word_count(page_count);
    TB_BITMAP_WORD *bitmap_data = static_cast<TB_BITMAP_WORD *>(kcalloc(sizeof(*bitmap_data), word_count));
    if (bitmap_data == NULL) {
        return RESULT_ERR_NOT_ENOUGH_MEMORY;
    }
    TB_BITMAP bitmap = {bitmap_data, word_count};
    tb_bitmap_set_bits(&bitmap, 0, page_count);
    UNCOMMITTED_OBJECT *uobject = static_cast<UNCOMMITTED_OBJECT *>(kmalloc(sizeof(*uobject)));
    if (uobject == NULL) {
        kfree(bitmap_data);
        return RESULT_ERR_NOT_ENOUGH_MEMORY;
    }
    uobject->object = object;
    uobject->bitmap = bitmap;
    *object_out = uobject;
    return RESULT_OK;
}
static void delete_uncommited_object(UNCOMMITTED_OBJECT *object) {
    kfree(object->bitmap.words);
    kfree(object);
}

static bool is_page_uncommitted(UNCOMMITTED_OBJECT const *uobject, long page_index) {
    return tb_bitmap_is_bit_set(&uobject->bitmap, page_index);
}
static void mark_page_committed(UNCOMMITTED_OBJECT *uobject, long page_index) {
    tb_bitmap_clear_bit(&uobject->bitmap, page_index);
}
static bool has_uncommitted_pages(UNCOMMITTED_OBJECT const *uobject) {
    return tb_bitmap_find_first_set_bit(&uobject->bitmap, 0) != BITMAP_NOT_FOUND;
}
static bool get_uncommited_count(UNCOMMITTED_OBJECT const *uobject) {
    long count = 0;
    for (long i = 0; i < uobject->object->size / hal_mmu_page_size; i++) {
        if (is_page_uncommitted(uobject, i)) {
            count++;
        }
    }
    return count;
}

static RESULT add_avail_object(VMM_ADDRSPACE *addrspace, VMM_OBJECT *object);
RESULT vmm_create_addrspace(VMM_ADDRSPACE **addrspace_out, void *base, long size, bool is_user) {
    HAL_ADDRSPACE *hal_addrspace = NULL;
    VMM_ADDRSPACE *addrspace = NULL;
    VMM_OBJECT *object = NULL;
    RESULT res = hal_mmu_create_addrspace(&hal_addrspace, base, size / hal_mmu_page_size, is_user);
    if (res != RESULT_OK) {
        goto out;
    }
    addrspace = static_cast<VMM_ADDRSPACE *>(kmalloc(sizeof(*addrspace)));
    if (addrspace == NULL) {
        res = RESULT_ERR_NOT_ENOUGH_MEMORY;
        goto out;
    }
    addrspace->hal_addrspace = hal_addrspace;
    addrspace->is_user = is_user;
    res = create_object(&object, PHYS_PTR(0), addrspace, base, size, VMM_MAP_FLAG_NONE);
    if (res != RESULT_OK) {
        goto out;
    }
    res = add_avail_object(addrspace, object);
    if (res != RESULT_OK) {
        goto out;
    }
    *addrspace_out = addrspace;
    res = RESULT_OK;
out:
    if (res != RESULT_OK) {
        delete_object(object);
        hal_mmu_delete_addrspace(hal_addrspace);
        kfree(addrspace);
    }
    return res;
}
void vmm_delete_addrspace(VMM_ADDRSPACE *addrspace) {
    if (addrspace == NULL) {
        return;
    }
    hal_mmu_delete_addrspace(addrspace->hal_addrspace);
    kfree(addrspace);
}

void vmm_snapshot_current_to_addrspace(VMM_ADDRSPACE *addrspace) {
    hal_mmu_snapshot_current_to_addrspace(addrspace->hal_addrspace);
}
void vmm_load_from_addrspace(VMM_ADDRSPACE *addrspace) {
    hal_mmu_load_from_addrspace(addrspace->hal_addrspace);
    hal_flush_tlb();
}

static void remove_from_avail_objects(VMM_ADDRSPACE *addrspace, VMM_OBJECT *object) {
    remove_from_arraylist(object, addrspace->avail_objects, &addrspace->avail_objects_len);
}
static VMM_OBJECT *insert_into_avail_objects(VMM_ADDRSPACE *addrspace, VMM_OBJECT *object, long insert_idx) {
    return static_cast<VMM_OBJECT *>(insert_into_arraylist(object, insert_idx, addrspace->avail_objects, &addrspace->avail_objects_len));
}
static void remove_from_allocated_objects(VMM_ADDRSPACE *addrspace, VMM_OBJECT *object) {
    remove_from_arraylist(object, addrspace->allocated_objects, &addrspace->allocated_objects_len);
}
static VMM_OBJECT *insert_into_allocated_objects(VMM_ADDRSPACE *addrspace, VMM_OBJECT *object, long insert_idx) {
    return static_cast<VMM_OBJECT *>(insert_into_arraylist(object, insert_idx, addrspace->allocated_objects, &addrspace->allocated_objects_len));
}
static void remove_from_uncommitted_objects(VMM_ADDRSPACE *addrspace, UNCOMMITTED_OBJECT *object) {
    remove_from_arraylist(object, addrspace->uncommitted_objects, &addrspace->uncommitted_objects_len);
}
static UNCOMMITTED_OBJECT *insert_into_uncommitted_objects(VMM_ADDRSPACE *addrspace, UNCOMMITTED_OBJECT *uobject, long insert_idx) {
    return static_cast<UNCOMMITTED_OBJECT *>(insert_into_arraylist(uobject, insert_idx, addrspace->uncommitted_objects, &addrspace->uncommitted_objects_len));
}

static void take_avail_object(VMM_OBJECT **out, VMM_ADDRSPACE *addrspace, VMM_OBJECT *object) {
    VMM_OBJECT *new_obj = static_cast<VMM_OBJECT *>(kmalloc(sizeof(*new_obj)));
    tb_assert(new_obj != NULL); /* TODO: Handle errors */
    *new_obj = *object;
    *out = new_obj;
    remove_from_avail_objects(addrspace, object);
}
static bool take_avail_object_with_min_size(VMM_OBJECT **out, VMM_ADDRSPACE *addrspace, long page_count) {
    tb_assert(0 < page_count);
    for (long i = 0; i < addrspace->avail_objects_len; i++) {
        VMM_OBJECT *avail_obj = &addrspace->avail_objects[i];
        long obj_page_count = tb_size_to_blocks(avail_obj->size, hal_mmu_page_size);
        if (page_count <= obj_page_count) {
            take_avail_object(out, addrspace, avail_obj);
            return true;
        }
    }
    return false;
}
static bool take_avail_object_including(VMM_OBJECT **out, VMM_ADDRSPACE *addrspace, uintptr_t start_addr, uintptr_t end_addr) {
    for (long i = 0; i < addrspace->avail_objects_len; i++) {
        VMM_OBJECT *avail_obj = &addrspace->avail_objects[i];
        uintptr_t obj_start_addr = (uintptr_t)avail_obj->base;
        uintptr_t obj_end_addr = (uintptr_t)avail_obj->base + avail_obj->size - 1;
        if ((obj_start_addr <= start_addr) && (start_addr <= obj_end_addr) && (obj_start_addr <= end_addr) && (end_addr <= obj_end_addr)) {
            take_avail_object(out, addrspace, avail_obj);
            return true;
        }
    }
    return false;
}
static RESULT add_avail_object(VMM_ADDRSPACE *addrspace, VMM_OBJECT *object) {
    uintptr_t new_start = (uintptr_t)object->base;
    long new_size = (uintptr_t)object->size;
    tb_assert(0 < new_size);
    tb_assert(tb_is_aligned(new_size, hal_mmu_page_size));
    uintptr_t new_end = new_start + new_size - 1;

    /* Verify that it doesn't overlap with existing objects, and find sorted position to insert to. */
    long insert_pos = addrspace->avail_objects_len;
    for (long i = 0; i < addrspace->avail_objects_len; i++) {
        VMM_OBJECT *old_object = &addrspace->avail_objects[i];
        uintptr_t old_start = (uintptr_t)old_object->base;
        uintptr_t old_end = old_start + old_object->size - 1;
        tb_assert(new_end < old_start || old_end < new_start);
        if (insert_pos == addrspace->avail_objects_len && new_start < old_start) {
            insert_pos = i;
        }
    }
    VMM_OBJECT *new_list = insert_into_avail_objects(addrspace, object, insert_pos);
    if (new_list == NULL) {
        return RESULT_ERR_NOT_ENOUGH_MEMORY;
    }
    addrspace->avail_objects = new_list;
    return RESULT_OK;
}
static UNCOMMITTED_OBJECT *find_object_in_uncommitted(VMM_ADDRSPACE *addrspace, uintptr_t addr) {
    uintptr_t page_base = tb_align_down(addr, hal_mmu_page_size);
    for (long i = 0; i < addrspace->uncommitted_objects_len; i++) {
        UNCOMMITTED_OBJECT *uobj = &addrspace->uncommitted_objects[i];
        uintptr_t uobj_start = (uintptr_t)uobj->object->base;
        uintptr_t uobj_end = uobj_start + uobj->object->size - 1;
        if ((uobj_start <= page_base) && (page_base <= uobj_end)) {
            return uobj;
        }
    }
    return NULL;
}

/******************************************************************************/

static VMM_ADDRSPACE *s_kernel_addrspace;
static VMM_ADDRSPACE *s_current_user_addrspace; /* Non-owning reference */

VMM_ADDRSPACE *vmm_kernel_addrspace(void) {
    enter_critical_section();
    if (s_kernel_addrspace == NULL) {
        void *kernel_start = hal_mmu_kernel_vm_start();
        long kernel_size = (uintptr_t)hal_mmu_kernel_vm_end() - (uintptr_t)kernel_start + 1;
        VMM_ADDRSPACE *as;
        tb_assert(vmm_create_addrspace(&as, kernel_start, kernel_size, false) == RESULT_OK);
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
        hal_mmu_snapshot_current_to_addrspace(s_current_user_addrspace->hal_addrspace);
    }
    hal_mmu_load_from_addrspace(addrspace->hal_addrspace);
    hal_flush_tlb();
    s_current_user_addrspace = addrspace;
    leave_critical_section();
}
VMM_ADDRSPACE *vmm_addrspace_of(void *ptr) {
    VMM_ADDRSPACE *res;
    enter_critical_section();
    if (((uintptr_t)hal_mmu_kernel_vm_start() <= (uintptr_t)ptr) && ((uintptr_t)ptr <= (uintptr_t)hal_mmu_kernel_vm_end())) {
        /* Kernel VM */
        res = vmm_kernel_addrspace();
    } else if ((uintptr_t)ptr < (uintptr_t)hal_kernel_space_base()) {
        /* Userspace address */
        res = s_current_user_addrspace;
    } else {
        /* Kernel image, scratch page, etc... */
        res = NULL;
    }
    leave_critical_section();
    return res;
}
void *vmm_ezmap(PHYS_PTR phys_base, long size) {
    VMM_OBJECT *object;
    void *ptr = vmm_map_unaligned(
        &object,
        vmm_kernel_addrspace(),
        phys_base,
        size,
        VMM_MAP_FLAG_WRITE);
    tb_assert(ptr != NULL);
    return ptr;
}
RESULT vmm_alloc_object(VMM_OBJECT **object_out, VMM_ADDRSPACE *addrspace, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags) {
    enter_critical_section();
    RESULT res;
    tb_assert(0 < size);
    long page_count = tb_size_to_blocks(size, hal_mmu_page_size);
    long new_size = page_count * hal_mmu_page_size;
    if (!is_vmm_no_phys(phys_base)) {
        tb_assert(phys_base.addr % hal_mmu_page_size == 0);
    }
    VMM_OBJECT *new_object = NULL;
    UNCOMMITTED_OBJECT *uobject = NULL;
    VMM_OBJECT *new_alloc_list = NULL;
    UNCOMMITTED_OBJECT *new_uobj_list = NULL;

    res = create_object(&new_object, phys_base, addrspace, NULL, 0, flags);
    if (res != RESULT_OK) {
        goto out;
    }
    res = create_uncommitted_object(&uobject, new_object, page_count);
    if (res != RESULT_OK) {
        goto out;
    }
    VMM_OBJECT *old_object;
    if (!take_avail_object_with_min_size(&old_object, addrspace, page_count)) {
        res = RESULT_ERR_NOT_ENOUGH_MEMORY;
        goto out;
    }
    new_object->base = old_object->base;
    new_object->size = new_size;
    // Try to shrink the existing object.
    res = shrink_at_object_start(old_object, new_size);
    if (res == RESULT_OK && old_object->size != 0) {
        // If we can(and resulting size is non-zero), add it back to list (otherwise we drop this object).
        add_avail_object(addrspace, old_object);
    }
    new_uobj_list = insert_into_uncommitted_objects(addrspace, uobject, addrspace->uncommitted_objects_len);
    if (new_uobj_list == NULL) {
        res = RESULT_ERR_NOT_ENOUGH_MEMORY;
        goto out;
    }
    addrspace->uncommitted_objects = new_uobj_list;
    new_alloc_list = insert_into_allocated_objects(addrspace, new_object, addrspace->allocated_objects_len);
    if (new_alloc_list == NULL) {
        remove_from_uncommitted_objects(addrspace, &addrspace->uncommitted_objects[addrspace->uncommitted_objects_len - 1]);
        res = RESULT_ERR_NOT_ENOUGH_MEMORY;
        goto out;
    }
    addrspace->allocated_objects = new_alloc_list;
    res = RESULT_OK;
out:
    if (res != RESULT_OK) {
        delete_object(new_object);
        delete_uncommited_object(uobject);
    } else {
        *object_out = new_object;
    }
    leave_critical_section();
    return res;
}
RESULT vmm_alloc_object_at(VMM_OBJECT **object_out, VMM_ADDRSPACE *addrspace, void *virt_base, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags) {
    enter_critical_section();
    RESULT res;
    tb_assert(0 < size);
    long page_count = tb_size_to_blocks(size, hal_mmu_page_size);
    long new_size = page_count * hal_mmu_page_size;
    if (!is_vmm_no_phys(phys_base)) {
        tb_assert(phys_base.addr % hal_mmu_page_size == 0);
    }
    tb_assert(tb_is_aligned((uintptr_t)virt_base, hal_mmu_page_size));
    uintptr_t end_addr = (uintptr_t)virt_base + new_size - 1;
    VMM_OBJECT *new_object = NULL, *r_object = NULL;
    UNCOMMITTED_OBJECT *uobject = NULL;
    UNCOMMITTED_OBJECT *new_uobj_list = NULL;
    VMM_OBJECT *new_alloc_list = NULL;
    uintptr_t old_end = 0;
    uintptr_t old_start = 0;

    res = create_object(&new_object, phys_base, addrspace, NULL, 0, flags);
    if (res != RESULT_OK) {
        goto out;
    }
    res = create_object(&r_object, phys_base, addrspace, NULL, 0, flags);
    if (res != RESULT_OK) {
        goto out;
    }
    res = create_uncommitted_object(&uobject, new_object, page_count);
    if (res != RESULT_OK) {
        goto out;
    }
    VMM_OBJECT *l_object;
    if (!take_avail_object_including(&l_object, addrspace, (uintptr_t)virt_base, end_addr)) {
        res = RESULT_ERR_NOT_ENOUGH_MEMORY;
        goto out;
    }
    old_end = (uintptr_t)l_object->base + l_object->size - 1;
    old_start = (uintptr_t)l_object->base;
    new_object->base = virt_base;
    new_object->size = new_size;

    // Split into two objects
    if (old_start < (uintptr_t)virt_base) {
        long left_end = (uintptr_t)virt_base - 1;
        res = set_object_end(l_object, (void *)left_end);
        tb_assert(res == RESULT_OK);
        add_avail_object(addrspace, l_object);
    }
    if (end_addr < old_end) {
        long right_start = end_addr + 1;
        r_object->base = (void *)right_start;
        r_object->flags = l_object->flags;
        res = set_object_end(r_object, (void *)old_end);
        tb_assert(res == RESULT_OK);
        add_avail_object(addrspace, r_object);
    }
    new_uobj_list = insert_into_uncommitted_objects(addrspace, uobject, addrspace->uncommitted_objects_len);
    if (new_uobj_list == NULL) {
        res = RESULT_ERR_NOT_ENOUGH_MEMORY;
        goto out;
    }
    addrspace->uncommitted_objects = new_uobj_list;
    new_alloc_list = insert_into_allocated_objects(addrspace, new_object, addrspace->allocated_objects_len);
    if (new_alloc_list == NULL) {
        remove_from_uncommitted_objects(addrspace, &addrspace->uncommitted_objects[addrspace->uncommitted_objects_len - 1]);
        res = RESULT_ERR_NOT_ENOUGH_MEMORY;
        goto out;
    }
    addrspace->allocated_objects = new_alloc_list;
    res = RESULT_OK;
out:
    if (res != RESULT_OK) {
        delete_object(new_object);
        delete_object(r_object);
        delete_uncommited_object(uobject);
    } else {
        *object_out = new_object;
    }
    leave_critical_section();
    return res;
}
void vmm_free(VMM_OBJECT *object) {
    if (object == NULL) {
        return;
    }
    enter_critical_section();
    // Remove from uncommitted memory list =====================================
    UNCOMMITTED_OBJECT *uobject = find_object_in_uncommitted(object->addrspace, (uintptr_t)object->base);
    if (uobject != NULL) {
        remove_from_uncommitted_objects(object->addrspace, uobject);
        delete_uncommited_object(uobject);
    }
    // Free committed physical pages and unmap it ==============================
    void *ptr = object->base;
    while ((uintptr_t)ptr <= (uintptr_t)object->base + object->size - 1) {
        PHYS_PTR phys_ptr = 0;
        RESULT res = hal_mmu_virtual_to_physical(&phys_ptr, ptr);
        tb_assert(res == RESULT_OK);
        if (is_vmm_no_phys(object->phys_base)) {
            ALLOCATED_PAGE_INFO info(phys_ptr, 1);
            pmm_free(&info);
        }
        res = hal_mmu_unmap(ptr, 1);
        tb_assert(res == RESULT_OK);
        ptr = (void *)((uintptr_t)ptr + hal_mmu_page_size);
    }
    // Return object back to the tree
    add_avail_object(object->addrspace, object);
    remove_from_allocated_objects(object->addrspace, object);
    delete_object(object);
    leave_critical_section();
}
RESULT vmm_alloc_at(VMM_OBJECT **object_out, VMM_ADDRSPACE *addrspace, void *virt_base, long size, VMM_MAP_FLAGS flags) {
    return vmm_alloc_object_at(object_out, addrspace, virt_base, VMM_OBJECT_NO_PHYS, size, flags);
}
RESULT vmm_alloc(VMM_OBJECT **object_out, VMM_ADDRSPACE *addrspace, long size, VMM_MAP_FLAGS flags) {
    return vmm_alloc_object(object_out, addrspace, VMM_OBJECT_NO_PHYS, size, flags);
}
RESULT vmm_map(VMM_OBJECT **object_out, VMM_ADDRSPACE *addrspace, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags) {
    return vmm_alloc_object(object_out, addrspace, phys_base, size, flags);
}
RESULT vmm_map_at(VMM_OBJECT **object_out, VMM_ADDRSPACE *addrspace, void *virt_base, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags) {
    return vmm_alloc_object_at(object_out, addrspace, virt_base, phys_base, size, flags);
}
void *vmm_map_unaligned(VMM_OBJECT **object_out, VMM_ADDRSPACE *addrspace, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags) {
    uintptr_t offset = (uintptr_t)phys_base.addr % hal_mmu_page_size;
    PHYS_PTR page_base = phys_base.addr - offset;
    long actual_size = size + offset;

    RESULT res = vmm_map(object_out, addrspace, page_base, actual_size, flags);
    if (res != RESULT_OK) {
        return NULL;
    }
    return (void *)((uintptr_t)(*object_out)->base + offset);
}
void *vmm_map_unaligned_at(VMM_OBJECT **object_out, VMM_ADDRSPACE *addrspace, void *virt_base, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags) {
    uintptr_t offset = (uintptr_t)phys_base.addr % hal_mmu_page_size;
    PHYS_PTR page_base = phys_base.addr - offset;
    long actual_size = size + offset;

    RESULT res = vmm_map_at(object_out, addrspace, virt_base, page_base, actual_size, flags);
    if (res != RESULT_OK) {
        return NULL;
    }
    return (void *)((uintptr_t)(*object_out)->base + offset);
}

static void real_page_fault(HAL_TRAP_FRAME *frame) {
    hal_stacktrace_for_trap_frame(frame);
    panic("fatal memory access fault");
}
static void page_not_present(HAL_TRAP_FRAME *frame, bool was_write, void *ptr) {
    tb_printf(
        "NON-PRESENT PAGE: attempted to %s on page at %#08lx\n",
        was_write ? "write" : "read",
        (unsigned long)ptr);
    real_page_fault(frame);
}
void vmm_page_fault(void *ptr, bool was_present, bool was_write, bool was_user, HAL_TRAP_FRAME *frame) {
    PHYS_PTR translated_unused = 0;
    void *page_base = (void *)tb_align_down((uintptr_t)ptr, hal_mmu_page_size);
    // Is it valid address? ================================================
    if (hal_mmu_emulate(
            &translated_unused,
            ptr,
            (was_write ? VMM_MAP_FLAG_WRITE : VMM_MAP_FLAG_NONE) | (was_user ? VMM_MAP_FLAG_USER : VMM_MAP_FLAG_NONE)) == RESULT_OK) {
        // It's a valid access, but TLB was out of sync.
        hal_invlpg(ptr);
        return;
    }
    if (was_present) {
        tb_printf("ACCESS VIOLATION: attempted to %s on page at %#08lx\n",
                  was_write ? "write" : "read",
                  (unsigned long)ptr);
        real_page_fault(frame);
        return;
    }
    if (page_base == NULL) {
        tb_printf("NULL DEREFERENCE: attempted to %s on page at %#08lx\n",
                  was_write ? "write" : "read",
                  (unsigned long)ptr);
        real_page_fault(frame);
        return;
    }

    // See if it's an uncommitted object ===================================
    VMM_ADDRSPACE *addrspace = vmm_addrspace_of(page_base);
    if (addrspace == NULL) {
        // We don't know what this address is.
        page_not_present(frame, was_write, ptr);
        return;
    };

    UNCOMMITTED_OBJECT *uobject = find_object_in_uncommitted(addrspace, (uintptr_t)ptr);
    if (uobject == NULL) {
        // Not part of an uncommitted object.
        page_not_present(frame, was_write, ptr);
        return;
    }
    long page_index = ((uintptr_t)page_base - (uintptr_t)uobject->object->base) / hal_mmu_page_size;
    // It is an uncommitted object =========================================
    tb_assert(is_page_uncommitted(uobject, page_index));
    mark_page_committed(uobject, page_index);
    long page_count = 1;
    PHYS_PTR phys_ptr = 0;
    if (!is_vmm_no_phys(uobject->object->phys_base)) {
        phys_ptr.addr = uobject->object->phys_base.addr + (page_index * hal_mmu_page_size);
    } else {
        ALLOCATED_PAGE_INFO alloc_info(PHYS_PTR(0), 0);
        RESULT res = pmm_malloc(&alloc_info, page_count);
        tb_assert(res == RESULT_OK); /* TODO: Run the OOM killer */
        phys_ptr = alloc_info.base;
    };
    hal_mmu_map(page_base, phys_ptr, 1, uobject->object->flags | (uobject->object->addrspace->is_user ? VMM_MAP_FLAG_USER : VMM_MAP_FLAG_NONE));
    bool has_uncommitted = has_uncommitted_pages(uobject);
    if (!has_uncommitted) {
        VMM_ADDRSPACE *addrspace = uobject->object->addrspace;
        remove_from_uncommitted_objects(addrspace, uobject);
    }
}
void vmm_show(void) {
    VMM_ADDRSPACE *kas = vmm_kernel_addrspace();
    tb_printf("# Virtual memory information (Kernel address space)\n");
    tb_printf("\n");
    tb_printf("1. Unallocated virtual memory regions\n");
    tb_printf("| OBJECT     | BASE       | SIZE       | PAGES   |\n");
    tb_printf("+------------+------------+------------+---------+\n");
    for (long i = 0; i < kas->avail_objects_len; i++) {
        VMM_OBJECT *obj = &kas->avail_objects[i];
        tb_printf(
            "| %#10lx | %#10lx | %7ldKiB | %7ld |\n",
            (long)obj,
            (long)obj->base,
            (obj->size) / 1024,
            (obj->size / hal_mmu_page_size));
    }
    tb_printf("\n");
    tb_printf("2. Allocated virtual memory regions\n");
    tb_printf("| OBJECT     | PHYS-BASE  | VIRT-BASE  | SIZE       | PAGES   | FLAGS |\n");
    tb_printf("+------------+------------+------------+------------+---------+-------+\n");
    for (long i = 0; i < kas->allocated_objects_len; i++) {
        VMM_OBJECT *obj = &kas->allocated_objects[i];
        tb_printf("| %#10lx ", (long)obj);
        if (obj->phys_base.addr != VMM_OBJECT_NO_PHYS.addr) {
            tb_printf("| %#10lx ", (long)obj->phys_base.addr);
        } else {
            tb_printf("| N/A        ");
        }
        tb_printf(
            "| %#10lx | %7ldKiB | %7ld | ",
            (long)obj->base,
            obj->size / 1024,
            (obj->size / hal_mmu_page_size));
        tb_printf("%s", obj->flags & VMM_MAP_FLAG_WRITE ? "W" : "-");
        tb_printf("%s", obj->flags & VMM_MAP_FLAG_CACHE_INHIBIT ? "I" : "-");
        tb_printf("    |\n");
    }
    tb_printf("\n");
    tb_printf("3. Uncommited virtual memory regions\n");
    tb_printf("| PHYS-BASE  | VIRT-BASE  | SIZE       | PAGES   | UNCOMMITED PAGES    | FLAGS |\n");
    tb_printf("+------------+------------+------------+---------+---------------------+-------+\n");
    for (long i = 0; i < kas->uncommitted_objects_len; i++) {
        UNCOMMITTED_OBJECT *uobj = &kas->uncommitted_objects[i];
        VMM_OBJECT *obj = uobj->object;
        long uncommited_count = get_uncommited_count(uobj);
        if (obj->phys_base.addr != VMM_OBJECT_NO_PHYS.addr) {
            tb_printf("| %#10lx ", (long)obj->phys_base.addr);
        } else {
            tb_printf("| N/A        ");
        }
        tb_printf(
            "| %#10lx | %7ldKiB | %7ld | %7ld(%7ldKiB) | ",
            (long)obj->base,
            obj->size / 1024,
            (obj->size / hal_mmu_page_size),
            uncommited_count,
            (uncommited_count * hal_mmu_page_size) / 1024);
        tb_printf("%s", obj->flags & VMM_MAP_FLAG_WRITE ? "W" : "-");
        tb_printf("%s", obj->flags & VMM_MAP_FLAG_CACHE_INHIBIT ? "I" : "-");
        tb_printf("    |\n");
    }
    tb_printf("\n");
    tb_printf("FLAGS: W=Write, I=(cache)Inhibit\n");
}
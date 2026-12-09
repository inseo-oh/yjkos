/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <kernel/core.hh>
#include <kernel/hal.hh>
#include <kernel/mem/pmm.hh>
#include <kernel/mem/vmm.hh>
#include <kernel/mem/vmmflag.hh>
#include <kernel/msg.hh>
#include <kernel/phys.hh>
#include <kernel/result.hh>
#include <new.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.hh>
#include <toolbox/base.hh>
#include <toolbox/bitmap.hh>
#include <toolbox/util.hh>

static krnl::MSG msg("vmm");

static krnl::VMM_ADDRSPACE *s_kernel_addrspace;
static krnl::VMM_ADDRSPACE *s_current_user_addrspace; /* Non-owning reference */

static bool is_vmm_no_phys(krnl::PHYS_PTR ptr) {
    return ptr.addr == krnl::VMM_OBJECT_NO_PHYS.addr;
}
static krnl::RESULT create_object(krnl::VMM_OBJECT **object_out, krnl::PHYS_PTR phys_base, krnl::VMM_ADDRSPACE *addrspace, void *start, long size, krnl::VMM_MAP_FLAGS flags) {
    krnl::VMM_OBJECT *object = new (NOTHROW) krnl::VMM_OBJECT;
    if (object == NULL) {
        return krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
    }
    object->phys_base = phys_base;
    object->addrspace = addrspace;
    object->base = start;
    object->size = size;
    object->flags = flags;
    *object_out = object;
    return krnl::RESULT_OK;
}
static void delete_object(krnl::VMM_OBJECT *object) {
    delete object;
}

static krnl::RESULT shrink_at_object_start(krnl::VMM_OBJECT *object, long size) {
    long size_diff = object->size - size;
    if (size_diff < 0) {
        return krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
    }
    object->base = (void *)((uintptr_t)object->base + size);
    object->size = size_diff;
    return krnl::RESULT_OK;
}
static krnl::RESULT set_object_end(krnl::VMM_OBJECT *object, void *ptr) {
    uintptr_t end_exclusive = (uintptr_t)ptr + 1;
    long size = end_exclusive - ((uintptr_t)object->base);
    if (size == 0) {
        return krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
    }
    object->size = size;
    return krnl::RESULT_OK;
}

static krnl::RESULT create_uncommitted_object(krnl::UNCOMMITTED_OBJECT **object_out, krnl::VMM_OBJECT *object, long page_count) {
    long word_count = tb::bitmap::needed_word_count(page_count);
    tb::BITMAP_WORD *bitmap_data = new (NOTHROW) tb::BITMAP_WORD[word_count];
    if (bitmap_data == NULL) {
        return krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
    }
    tb::BITMAP bitmap = {bitmap_data, word_count};
    tb::bitmap::set_bits(&bitmap, 0, page_count);
    krnl::UNCOMMITTED_OBJECT *uobject = new (NOTHROW) krnl::UNCOMMITTED_OBJECT;
    if (uobject == NULL) {
        delete[] bitmap_data;
        return krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
    }
    uobject->object = object;
    uobject->bitmap = bitmap;
    *object_out = uobject;
    return krnl::RESULT_OK;
}
static void delete_uncommited_object(krnl::UNCOMMITTED_OBJECT *object) {
    if (object == NULL) {
        return;
    }
    delete[] object->bitmap.words;
    delete object;
}

static bool is_page_uncommitted(krnl::UNCOMMITTED_OBJECT const *uobject, long page_index) {
    return tb::bitmap::is_bit_set(&uobject->bitmap, page_index);
}
static void mark_page_committed(krnl::UNCOMMITTED_OBJECT *uobject, long page_index) {
    tb::bitmap::clear_bit(&uobject->bitmap, page_index);
}
static bool has_uncommitted_pages(krnl::UNCOMMITTED_OBJECT const *uobject) {
    return tb::bitmap::find_first_set_bit(&uobject->bitmap, 0) != tb::bitmap_not_found;
}
static long get_uncommited_count(krnl::UNCOMMITTED_OBJECT const *uobject) {
    long count = 0;
    for (long i = 0; i < uobject->object->size / krnl::hal::mmu_page_size; i++) {
        if (is_page_uncommitted(uobject, i)) {
            count++;
        }
    }
    return count;
}

static krnl::RESULT add_avail_object(krnl::VMM_ADDRSPACE *addrspace, krnl::VMM_OBJECT *object);
krnl::RESULT krnl::vmm::create_addrspace(krnl::VMM_ADDRSPACE **addrspace_out, void *base, long size, bool is_user) {
    krnl::hal::ADDRSPACE *hal_addrspace = NULL;
    krnl::VMM_ADDRSPACE *addrspace = NULL;
    krnl::VMM_OBJECT *object = NULL;
    krnl::RESULT res = krnl::hal::mmu_create_addrspace(&hal_addrspace, base, size / krnl::hal::mmu_page_size, is_user);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    addrspace = new (NOTHROW) krnl::VMM_ADDRSPACE();
    if (addrspace == NULL) {
        res = krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
        goto out;
    }
    addrspace->hal_addrspace = hal_addrspace;
    addrspace->is_user = is_user;
    res = create_object(&object, krnl::PHYS_PTR(0), addrspace, base, size, krnl::VMM_MAP_FLAG_NONE);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    res = add_avail_object(addrspace, object);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    *addrspace_out = addrspace;
    res = krnl::RESULT_OK;
out:
    if (res != krnl::RESULT_OK) {
        delete_object(object);
        krnl::hal::mmu_delete_addrspace(hal_addrspace);
        delete addrspace;
    }
    return res;
}
void krnl::vmm::delete_addrspace(krnl::VMM_ADDRSPACE *addrspace) {
    if (addrspace == NULL) {
        return;
    }
    krnl::hal::ADDRSPACE *hal_addrspace = addrspace->hal_addrspace;
    krnl::hal::mmu_delete_addrspace(hal_addrspace);
    delete addrspace;
}

void krnl::vmm::snapshot_current_to_addrspace(krnl::VMM_ADDRSPACE *addrspace) {
    krnl::hal::mmu_snapshot_current_to_addrspace(addrspace->hal_addrspace);
}
void krnl::vmm::load_from_addrspace(krnl::VMM_ADDRSPACE *addrspace) {
    enter_critical_section();
    krnl::hal::mmu_load_from_addrspace(addrspace->hal_addrspace);
    s_current_user_addrspace = addrspace;
    leave_critical_section();
}
static krnl::RESULT take_avail_object(krnl::VMM_OBJECT **out, krnl::VMM_ADDRSPACE *addrspace, krnl::VMM_OBJECT *object) {
    krnl::VMM_OBJECT *new_obj = new (NOTHROW) krnl::VMM_OBJECT;
    if (new_obj == NULL) {
        return krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
    }
    *new_obj = *object;
    *out = new_obj;
    addrspace->avail_objects.remove_by_item(object);
    return krnl::RESULT_OK;
}
static krnl::RESULT take_avail_object_with_min_size(krnl::VMM_OBJECT **out, krnl::VMM_ADDRSPACE *addrspace, long page_count) {
    tb_assert(0 < page_count);
    for (long i = 0; i < addrspace->avail_objects.len(); i++) {
        krnl::VMM_OBJECT *avail_obj = &addrspace->avail_objects[i];
        long obj_page_count = tb::util::size_to_blocks(avail_obj->size, krnl::hal::mmu_page_size);
        if (page_count <= obj_page_count) {
            return take_avail_object(out, addrspace, avail_obj);
        }
    }
    return krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
}
static krnl::RESULT take_avail_object_including(krnl::VMM_OBJECT **out, krnl::VMM_ADDRSPACE *addrspace, uintptr_t start_addr, uintptr_t end_addr) {
    for (long i = 0; i < addrspace->avail_objects.len(); i++) {
        krnl::VMM_OBJECT *avail_obj = &addrspace->avail_objects[i];
        uintptr_t obj_start_addr = (uintptr_t)avail_obj->base;
        uintptr_t obj_end_addr = (uintptr_t)avail_obj->base + avail_obj->size - 1;
        if ((obj_start_addr <= start_addr) && (start_addr <= obj_end_addr) && (obj_start_addr <= end_addr) && (end_addr <= obj_end_addr)) {
            return take_avail_object(out, addrspace, avail_obj);
        }
    }
    return krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
}
static krnl::RESULT add_avail_object(krnl::VMM_ADDRSPACE *addrspace, krnl::VMM_OBJECT *object) {
    uintptr_t new_start = (uintptr_t)object->base;
    long new_size = (uintptr_t)object->size;
    tb_assert(0 < new_size);
    tb_assert(tb::util::is_aligned(new_size, krnl::hal::mmu_page_size));
    uintptr_t new_end = new_start + new_size - 1;

    /* Verify that it doesn't overlap with existing objects, and find sorted position to insert to. */
    long insert_pos = addrspace->avail_objects.len();
    for (long i = 0; i < addrspace->avail_objects.len(); i++) {
        krnl::VMM_OBJECT *old_object = &addrspace->avail_objects[i];
        uintptr_t old_start = (uintptr_t)old_object->base;
        uintptr_t old_end = old_start + old_object->size - 1;
        tb_assert(new_end < old_start || old_end < new_start);
        if (insert_pos == addrspace->avail_objects.len() && new_start < old_start) {
            insert_pos = i;
        }
    }
    return addrspace->avail_objects.insert(object, insert_pos);
}
static void remove_avail_object_at(krnl::VMM_ADDRSPACE *addrspace, void *base) {
    for (long i = 0; i < addrspace->avail_objects.len(); i++) {
        if (addrspace->avail_objects[i].base == base) {
            addrspace->avail_objects.remove_by_index(i);
            return;
        }
    }
    tb_assert(!"available object was not found");
}
static krnl::UNCOMMITTED_OBJECT *find_object_in_uncommitted(krnl::VMM_ADDRSPACE *addrspace, uintptr_t addr) {
    uintptr_t page_base = tb::util::align_down(addr, krnl::hal::mmu_page_size);
    for (long i = 0; i < addrspace->uncommitted_objects.len(); i++) {
        krnl::UNCOMMITTED_OBJECT *uobj = &addrspace->uncommitted_objects[i];
        uintptr_t uobj_start = (uintptr_t)uobj->object->base;
        uintptr_t uobj_end = uobj_start + uobj->object->size - 1;
        if ((uobj_start <= page_base) && (page_base <= uobj_end)) {
            return uobj;
        }
    }
    return NULL;
}

/******************************************************************************/

krnl::VMM_ADDRSPACE *krnl::vmm::kernel_addrspace(void) {
    enter_critical_section();
    if (s_kernel_addrspace == NULL) {
        void *kernel_start = krnl::hal::mmu_kernel_vm_start();
        long kernel_size = (uintptr_t)krnl::hal::mmu_kernel_vm_end() - (uintptr_t)kernel_start + 1;
        krnl::VMM_ADDRSPACE *as;
        tb_assert(krnl::vmm::create_addrspace(&as, kernel_start, kernel_size, false) == krnl::RESULT_OK);
        s_kernel_addrspace = as;
    }
    leave_critical_section();
    return s_kernel_addrspace;
}
krnl::VMM_ADDRSPACE *krnl::vmm::current_user_addrspace(void) {
    return s_current_user_addrspace;
}
void krnl::vmm::switch_to_user_addrspace(krnl::VMM_ADDRSPACE *addrspace) {
    enter_critical_section();
    if (s_current_user_addrspace != NULL) {
        krnl::hal::mmu_snapshot_current_to_addrspace(s_current_user_addrspace->hal_addrspace);
    }
    krnl::hal::mmu_load_from_addrspace(addrspace->hal_addrspace);
    s_current_user_addrspace = addrspace;
    leave_critical_section();
}
krnl::VMM_ADDRSPACE *krnl::vmm::addrspace_of(void *ptr) {
    krnl::VMM_ADDRSPACE *res;
    enter_critical_section();
    if (((uintptr_t)krnl::hal::mmu_kernel_vm_start() <= (uintptr_t)ptr) && ((uintptr_t)ptr <= (uintptr_t)krnl::hal::mmu_kernel_vm_end())) {
        /* Kernel VM */
        res = krnl::vmm::kernel_addrspace();
    } else if ((uintptr_t)ptr < (uintptr_t)krnl::hal::mmu_kernel_space_base()) {
        /* Userspace address */
        res = s_current_user_addrspace;
    } else {
        /* Kernel image, scratch page, etc... */
        res = NULL;
    }
    leave_critical_section();
    return res;
}
void *krnl::vmm::ezmap(krnl::PHYS_PTR phys_base, long size) {
    krnl::VMM_OBJECT *object;
    void *ptr = krnl::vmm::map_unaligned(
        &object,
        krnl::vmm::kernel_addrspace(),
        phys_base,
        size,
        krnl::VMM_MAP_FLAG_WRITE);
    tb_assert(ptr != NULL);
    return ptr;
}
krnl::RESULT krnl::vmm::alloc_object(krnl::VMM_OBJECT **object_out, krnl::VMM_ADDRSPACE *addrspace, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags) {
    enter_critical_section();
    krnl::RESULT res;
    tb_assert(0 < size);
    long page_count = tb::util::size_to_blocks(size, krnl::hal::mmu_page_size);
    long new_size = page_count * krnl::hal::mmu_page_size;
    if (!is_vmm_no_phys(phys_base)) {
        tb_assert(phys_base.addr % krnl::hal::mmu_page_size == 0);
    }
    krnl::VMM_OBJECT *new_object = NULL;
    krnl::VMM_OBJECT *old_object = NULL;
    krnl::UNCOMMITTED_OBJECT *uobject = NULL;
    krnl::VMM_OBJECT orig_object_copy;

    res = create_object(&new_object, phys_base, addrspace, NULL, 0, flags);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    res = create_uncommitted_object(&uobject, new_object, page_count);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    res = take_avail_object_with_min_size(&old_object, addrspace, page_count);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    orig_object_copy = *old_object;
    new_object->base = old_object->base;
    new_object->size = new_size;
    // Try to shrink the existing object.
    res = shrink_at_object_start(old_object, new_size);
    if (res != krnl::RESULT_OK) {
        *old_object = orig_object_copy;
        add_avail_object(addrspace, old_object);
        goto out;
    }
    if (old_object->size != 0) {
        // If we can(and resulting size is non-zero), add it back to list (otherwise we drop this object).
        res = add_avail_object(addrspace, old_object);
        if (res != krnl::RESULT_OK) {
            *old_object = orig_object_copy;
            add_avail_object(addrspace, old_object);
            goto out;
        }
    }
    res = addrspace->uncommitted_objects.push(uobject);
    if (res != krnl::RESULT_OK) {
        if (old_object->size != 0) {
            remove_avail_object_at(addrspace, old_object->base);
        }
        *old_object = orig_object_copy;
        add_avail_object(addrspace, old_object);
        goto out;
    }
    res = addrspace->allocated_objects.push(new_object);
    if (res != krnl::RESULT_OK) {
        addrspace->uncommitted_objects.pop();
        if (old_object->size != 0) {
            remove_avail_object_at(addrspace, old_object->base);
        }
        *old_object = orig_object_copy;
        add_avail_object(addrspace, old_object);
        goto out;
    }
    res = krnl::RESULT_OK;
out:
    delete_object(old_object);
    if (res != krnl::RESULT_OK) {
        delete_object(new_object);
        delete_uncommited_object(uobject);
    } else {
        *object_out = new_object;
    }
    leave_critical_section();
    return res;
}
krnl::RESULT krnl::vmm::alloc_object_at(krnl::VMM_OBJECT **object_out, krnl::VMM_ADDRSPACE *addrspace, void *virt_base, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags) {
    enter_critical_section();
    krnl::RESULT res;
    tb_assert(0 < size);
    long page_count = tb::util::size_to_blocks(size, krnl::hal::mmu_page_size);
    long new_size = page_count * krnl::hal::mmu_page_size;
    if (!is_vmm_no_phys(phys_base)) {
        tb_assert(phys_base.addr % krnl::hal::mmu_page_size == 0);
    }
    tb_assert(tb::util::is_aligned((uintptr_t)virt_base, krnl::hal::mmu_page_size));
    uintptr_t end_addr = (uintptr_t)virt_base + new_size - 1;
    krnl::VMM_OBJECT *new_object = NULL, *r_object = NULL;
    krnl::VMM_OBJECT *l_object = NULL;
    krnl::UNCOMMITTED_OBJECT *uobject = NULL;
    krnl::VMM_OBJECT orig_object_copy;
    uintptr_t old_end = 0;
    uintptr_t old_start = 0;
    bool has_left = false;
    bool has_right = false;

    res = create_object(&new_object, phys_base, addrspace, NULL, 0, flags);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    res = create_object(&r_object, phys_base, addrspace, NULL, 0, flags);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    res = create_uncommitted_object(&uobject, new_object, page_count);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    res = take_avail_object_including(&l_object, addrspace, (uintptr_t)virt_base, end_addr);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    orig_object_copy = *l_object;
    old_end = (uintptr_t)orig_object_copy.base + orig_object_copy.size - 1;
    old_start = (uintptr_t)orig_object_copy.base;
    new_object->base = virt_base;
    new_object->size = new_size;

    has_left = old_start < (uintptr_t)virt_base;
    has_right = end_addr < old_end;
    if (has_left) {
        l_object->base = orig_object_copy.base;
        res = set_object_end(l_object, (void *)((uintptr_t)virt_base - 1));
        tb_assert(res == krnl::RESULT_OK);
    }
    if (has_left && has_right) {
        r_object->base = (void *)(end_addr + 1);
        r_object->flags = orig_object_copy.flags;
        res = set_object_end(r_object, (void *)old_end);
        tb_assert(res == krnl::RESULT_OK);
    } else if (has_right) {
        l_object->base = (void *)(end_addr + 1);
        res = set_object_end(l_object, (void *)old_end);
        tb_assert(res == krnl::RESULT_OK);
    }
    if (has_left || has_right) {
        res = add_avail_object(addrspace, l_object);
        if (res != krnl::RESULT_OK) {
            *l_object = orig_object_copy;
            add_avail_object(addrspace, l_object);
            goto out;
        }
    }
    if (has_left && has_right) {
        res = add_avail_object(addrspace, r_object);
        if (res != krnl::RESULT_OK) {
            remove_avail_object_at(addrspace, l_object->base);
            *l_object = orig_object_copy;
            add_avail_object(addrspace, l_object);
            goto out;
        }
    }
    res = addrspace->uncommitted_objects.push(uobject);
    if (res != krnl::RESULT_OK) {
        if (has_left || has_right) {
            remove_avail_object_at(addrspace, l_object->base);
        }
        if (has_left && has_right) {
            remove_avail_object_at(addrspace, r_object->base);
        }
        *l_object = orig_object_copy;
        add_avail_object(addrspace, l_object);
        goto out;
    }
    res = addrspace->allocated_objects.push(new_object);
    if (res != krnl::RESULT_OK) {
        addrspace->uncommitted_objects.pop();
        if (has_left || has_right) {
            remove_avail_object_at(addrspace, l_object->base);
        }
        if (has_left && has_right) {
            remove_avail_object_at(addrspace, r_object->base);
        }
        *l_object = orig_object_copy;
        add_avail_object(addrspace, l_object);
        goto out;
    }
    res = krnl::RESULT_OK;
out:
    delete_object(l_object);
    delete_object(r_object);
    if (res != krnl::RESULT_OK) {
        delete_object(new_object);
        delete_uncommited_object(uobject);
    } else {
        *object_out = new_object;
    }
    leave_critical_section();
    return res;
}
void krnl::vmm::free(krnl::VMM_OBJECT *object) {
    if (object == NULL) {
        return;
    }
    enter_critical_section();
    krnl::UNCOMMITTED_OBJECT *uobject = find_object_in_uncommitted(object->addrspace, (uintptr_t)object->base);

    krnl::VMM_ADDRSPACE *old_addrspace = s_current_user_addrspace;
    bool switched_addrspace = false;
    long page_count = object->size / krnl::hal::mmu_page_size;
    for (long page_index = 0; page_index < page_count; page_index++) {
        if (uobject != NULL && is_page_uncommitted(uobject, page_index)) {
            continue;
        }
        if (old_addrspace == NULL) {
            old_addrspace = krnl::vmm::kernel_addrspace();
        }
        if (!switched_addrspace && object->addrspace != old_addrspace) {
            krnl::vmm::switch_to_user_addrspace(object->addrspace);
            switched_addrspace = true;
        }

        void *ptr = (void *)((uintptr_t)object->base + (page_index * krnl::hal::mmu_page_size));
        krnl::PHYS_PTR phys_ptr = 0;
        krnl::RESULT res = krnl::hal::mmu_virtual_to_physical(&phys_ptr, ptr);
        tb_assert(res == krnl::RESULT_OK);
        res = krnl::hal::mmu_unmap(ptr, 1);
        tb_assert(res == krnl::RESULT_OK);
        if (is_vmm_no_phys(object->phys_base)) {
            krnl::ALLOCATED_PAGE_INFO info(phys_ptr, 1);
            krnl::pmm::free(&info);
        }
    }
    if (uobject != NULL) {
        object->addrspace->uncommitted_objects.remove_by_item(uobject);
        delete_uncommited_object(uobject);
    }
    if (switched_addrspace) {
        krnl::vmm::switch_to_user_addrspace(old_addrspace);
    }
    // Return object back to the tree
    add_avail_object(object->addrspace, object);
    object->addrspace->allocated_objects.remove_by_item(object);
    delete_object(object);
    leave_critical_section();
}
krnl::RESULT krnl::vmm::alloc_at(krnl::VMM_OBJECT **object_out, krnl::VMM_ADDRSPACE *addrspace, void *virt_base, long size, krnl::VMM_MAP_FLAGS flags) {
    return krnl::vmm::alloc_object_at(object_out, addrspace, virt_base, krnl::VMM_OBJECT_NO_PHYS, size, flags);
}
krnl::RESULT krnl::vmm::alloc(krnl::VMM_OBJECT **object_out, krnl::VMM_ADDRSPACE *addrspace, long size, krnl::VMM_MAP_FLAGS flags) {
    return krnl::vmm::alloc_object(object_out, addrspace, krnl::VMM_OBJECT_NO_PHYS, size, flags);
}
krnl::RESULT krnl::vmm::map(krnl::VMM_OBJECT **object_out, krnl::VMM_ADDRSPACE *addrspace, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags) {
    return krnl::vmm::alloc_object(object_out, addrspace, phys_base, size, flags);
}
krnl::RESULT krnl::vmm::map_at(krnl::VMM_OBJECT **object_out, krnl::VMM_ADDRSPACE *addrspace, void *virt_base, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags) {
    return krnl::vmm::alloc_object_at(object_out, addrspace, virt_base, phys_base, size, flags);
}
void *krnl::vmm::map_unaligned(krnl::VMM_OBJECT **object_out, krnl::VMM_ADDRSPACE *addrspace, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags) {
    uintptr_t offset = (uintptr_t)phys_base.addr % krnl::hal::mmu_page_size;
    krnl::PHYS_PTR page_base = phys_base.addr - offset;
    long actual_size = size + offset;

    krnl::RESULT res = krnl::vmm::map(object_out, addrspace, page_base, actual_size, flags);
    if (res != krnl::RESULT_OK) {
        return NULL;
    }
    return (void *)((uintptr_t)(*object_out)->base + offset);
}
void *krnl::vmm::map_unaligned_at(krnl::VMM_OBJECT **object_out, krnl::VMM_ADDRSPACE *addrspace, void *virt_base, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags) {
    uintptr_t offset = (uintptr_t)phys_base.addr % krnl::hal::mmu_page_size;
    krnl::PHYS_PTR page_base = phys_base.addr - offset;
    long actual_size = size + offset;

    krnl::RESULT res = krnl::vmm::map_at(object_out, addrspace, virt_base, page_base, actual_size, flags);
    if (res != krnl::RESULT_OK) {
        return NULL;
    }
    return (void *)((uintptr_t)(*object_out)->base + offset);
}

static void real_page_fault(krnl::hal::TRAP_FRAME *frame) {
    krnl::hal::stacktrace_for_trap_frame(frame);
    krnl::panic("fatal memory access fault");
}
static void page_not_present(krnl::hal::TRAP_FRAME *frame, bool was_write, void *ptr) {
    msg(
        "NON-PRESENT PAGE: attempted to %s on page at %#08lx\n",
        was_write ? "write" : "read",
        (unsigned long)ptr);
    real_page_fault(frame);
}
void krnl::vmm::page_fault(void *ptr, bool was_present, bool was_write, bool was_user, krnl::hal::TRAP_FRAME *frame) {
    krnl::PHYS_PTR translated_unused = 0;
    void *page_base = (void *)tb::util::align_down((uintptr_t)ptr, krnl::hal::mmu_page_size);
    // Is it valid address? ================================================
    if (krnl::hal::mmu_emulate(
            &translated_unused,
            ptr,
            (was_write ? krnl::VMM_MAP_FLAG_WRITE : krnl::VMM_MAP_FLAG_NONE) | (was_user ? krnl::VMM_MAP_FLAG_USER : krnl::VMM_MAP_FLAG_NONE)) == krnl::RESULT_OK) {
        // It's a valid access, but TLB was out of sync.
        krnl::hal::cpu_flush_tlb();
        return;
    }
    if (was_present) {
        msg("ACCESS VIOLATION: attempted to %s on page at %#08lx\n",
            was_write ? "write" : "read",
            (unsigned long)ptr);
        real_page_fault(frame);
        return;
    }
    if (page_base == NULL) {
        msg("NULL DEREFERENCE: attempted to %s on page at %#08lx\n",
            was_write ? "write" : "read",
            (unsigned long)ptr);
        real_page_fault(frame);
        return;
    }

    // See if it's an uncommitted object ===================================
    krnl::VMM_ADDRSPACE *addrspace = krnl::vmm::addrspace_of(page_base);
    if (addrspace == NULL) {
        // We don't know what this address is.
        page_not_present(frame, was_write, ptr);
        return;
    };

    krnl::UNCOMMITTED_OBJECT *uobject = find_object_in_uncommitted(addrspace, (uintptr_t)ptr);
    if (uobject == NULL) {
        // Not part of an uncommitted object.
        page_not_present(frame, was_write, ptr);
        return;
    }
    long page_index = ((uintptr_t)page_base - (uintptr_t)uobject->object->base) / krnl::hal::mmu_page_size;
    // It is an uncommitted object =========================================
    tb_assert(is_page_uncommitted(uobject, page_index));
    krnl::PHYS_PTR phys_ptr = 0;
    bool allocated_phys = false;
    if (!is_vmm_no_phys(uobject->object->phys_base)) {
        phys_ptr.addr = uobject->object->phys_base.addr + (page_index * krnl::hal::mmu_page_size);
    } else {
        krnl::ALLOCATED_PAGE_INFO alloc_info(krnl::PHYS_PTR(0), 0);
        krnl::RESULT res = krnl::pmm::malloc(&alloc_info, 1);
        if (res != krnl::RESULT_OK) {
            msg("Out of memory: unable to commit page at %#08lx (%s)", (unsigned long)page_base, krnl::strerror(res));
            real_page_fault(frame);
            return;
        }
        phys_ptr = alloc_info.base;
        allocated_phys = true;
    };
    krnl::RESULT res = krnl::hal::mmu_map(page_base, phys_ptr, 1, uobject->object->flags | (uobject->object->addrspace->is_user ? krnl::VMM_MAP_FLAG_USER : krnl::VMM_MAP_FLAG_NONE));
    if (res != krnl::RESULT_OK) {
        if (allocated_phys) {
            krnl::ALLOCATED_PAGE_INFO alloc_info(phys_ptr, 1);
            krnl::pmm::free(&alloc_info);
        }
        msg("Unable to map page at %#08lx (%s)", (unsigned long)page_base, krnl::strerror(res));
        real_page_fault(frame);
        return;
    }
    mark_page_committed(uobject, page_index);
    bool has_uncommitted = has_uncommitted_pages(uobject);
    if (!has_uncommitted) {
        krnl::VMM_ADDRSPACE *addrspace = uobject->object->addrspace;
        addrspace->uncommitted_objects.remove_by_item(uobject);
    }
}
void krnl::vmm::show(void) {
    krnl::VMM_ADDRSPACE *kas = krnl::vmm::kernel_addrspace();
    tb_printf("# Virtual memory information (Kernel address space)\n");
    tb_printf("\n");
    tb_printf("1. Unallocated virtual memory regions\n");
    tb_printf("| OBJECT     | BASE       | SIZE       | PAGES   |\n");
    tb_printf("+------------+------------+------------+---------+\n");
    for (long i = 0; i < kas->avail_objects.len(); i++) {
        krnl::VMM_OBJECT *obj = &kas->avail_objects[i];
        tb_printf(
            "| %#10lx | %#10lx | %7ldKiB | %7ld |\n",
            (long)obj,
            (long)obj->base,
            (obj->size) / 1024,
            (obj->size / krnl::hal::mmu_page_size));
    }
    tb_printf("\n");
    tb_printf("2. Allocated virtual memory regions\n");
    tb_printf("| OBJECT     | PHYS-BASE  | VIRT-BASE  | SIZE       | PAGES   | FLAGS |\n");
    tb_printf("+------------+------------+------------+------------+---------+-------+\n");
    for (long i = 0; i < kas->allocated_objects.len(); i++) {
        krnl::VMM_OBJECT *obj = &kas->allocated_objects[i];
        tb_printf("| %#10lx ", (long)obj);
        if (obj->phys_base.addr != krnl::VMM_OBJECT_NO_PHYS.addr) {
            tb_printf("| %#10lx ", (long)obj->phys_base.addr);
        } else {
            tb_printf("| N/A        ");
        }
        tb_printf(
            "| %#10lx | %7ldKiB | %7ld | ",
            (long)obj->base,
            obj->size / 1024,
            (obj->size / krnl::hal::mmu_page_size));
        tb_printf("%s", obj->flags & krnl::VMM_MAP_FLAG_WRITE ? "W" : "-");
        tb_printf("    |\n");
    }
    tb_printf("\n");
    tb_printf("3. Uncommited virtual memory regions\n");
    tb_printf("| PHYS-BASE  | VIRT-BASE  | SIZE       | PAGES   | UNCOMMITED PAGES    | FLAGS |\n");
    tb_printf("+------------+------------+------------+---------+---------------------+-------+\n");
    for (long i = 0; i < kas->uncommitted_objects.len(); i++) {
        krnl::UNCOMMITTED_OBJECT *uobj = &kas->uncommitted_objects[i];
        krnl::VMM_OBJECT *obj = uobj->object;
        long uncommited_count = get_uncommited_count(uobj);
        if (obj->phys_base.addr != krnl::VMM_OBJECT_NO_PHYS.addr) {
            tb_printf("| %#10lx ", (long)obj->phys_base.addr);
        } else {
            tb_printf("| N/A        ");
        }
        tb_printf(
            "| %#10lx | %7ldKiB | %7ld | %7ld(%7ldKiB) | ",
            (long)obj->base,
            obj->size / 1024,
            (obj->size / krnl::hal::mmu_page_size),
            uncommited_count,
            (uncommited_count * krnl::hal::mmu_page_size) / 1024);
        tb_printf("%s", obj->flags & krnl::VMM_MAP_FLAG_WRITE ? "W" : "-");
        tb_printf("    |\n");
    }
    tb_printf("\n");
    tb_printf("FLAGS: W=Write\n");
}

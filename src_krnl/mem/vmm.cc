// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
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

static krnl::vmm::ADDRSPACE *s_kernel_addrspace;
static krnl::vmm::ADDRSPACE *s_current_user_addrspace; // Non-owning reference

static bool is_vmm_no_phys(krnl::PHYS_PTR phys_ptr) {
    return phys_ptr.phys_addr == krnl::vmm::OBJ_NO_PHYS.phys_addr;
}
krnl::RESULT krnl::vmm::OBJ::shrink_at_start(long bytes_to_remove) {
    long size_diff = this->size_bytes - bytes_to_remove;
    if (size_diff < 0) {
        return krnl::RESULT_ERR_NOT_ENOUGH_MEM;
    }
    this->virt_base = (void *)((uintptr_t)this->virt_base + bytes_to_remove);
    this->size_bytes = size_diff;
    return krnl::RESULT_OK;
}
krnl::RESULT krnl::vmm::OBJ::set_inclusive_end_addr(void *inclusive_end_addr) {
    uintptr_t end_exclusive = (uintptr_t)inclusive_end_addr + 1;
    long new_size_bytes = end_exclusive - ((uintptr_t)this->virt_base);
    if (new_size_bytes == 0) {
        return krnl::RESULT_ERR_NOT_ENOUGH_MEM;
    }
    this->size_bytes = new_size_bytes;
    return krnl::RESULT_OK;
}

static krnl::RESULT create_uncommitted_obj(krnl::vmm::UNCOMMITTED_OBJ *obj_out, krnl::vmm::OBJ *obj, long page_count) {
    long word_count = tb::BITMAP::needed_word_count(page_count);
    tb::BITMAP_WORD *bitmap_data = new (NOTHROW) tb::BITMAP_WORD[word_count];
    if (bitmap_data == NULL) {
        return krnl::RESULT_ERR_NOT_ENOUGH_MEM;
    }
    tb::BITMAP bitmap = {bitmap_data, word_count};
    bitmap.set_bits(0, page_count);
    obj_out->virt_obj = obj;
    obj_out->bitmap = bitmap;
    return krnl::RESULT_OK;
}
static void free_uncommitted_obj_bitmap(krnl::vmm::UNCOMMITTED_OBJ *uncommitted_obj) {
    if (uncommitted_obj != NULL) {
        delete[] uncommitted_obj->bitmap.words;
        uncommitted_obj->bitmap.words = NULL;
        uncommitted_obj->bitmap.words_len = 0;
    }
}

bool krnl::vmm::UNCOMMITTED_OBJ::is_page_uncommitted(long page_idx) const {
    return this->bitmap.is_bit_set(page_idx);
}
void krnl::vmm::UNCOMMITTED_OBJ::mark_page_committed(long page_idx) {
    this->bitmap.clear_bit(page_idx);
}
bool krnl::vmm::UNCOMMITTED_OBJ::has_uncommitted_pages(void) const {
    return this->bitmap.find_first_set_bit(0) != tb::bitmap_not_found;
}
long krnl::vmm::UNCOMMITTED_OBJ::uncommitted_count(void) const {
    long count = 0;
    for (long i = 0; i < this->virt_obj->size_bytes / krnl::hal::mmu_page_size; i++) {
        if (this->is_page_uncommitted(i)) {
            count++;
        }
    }
    return count;
}

krnl::vmm::ADDRSPACE::~ADDRSPACE() {
    while (0 < this->allocated_objs.len()) {
        this->allocated_objs[0]->release();
    }
    if (this->hal_addrspace != NULL) {
        krnl::hal::mmu_delete_addrspace(this->hal_addrspace);
    }
}

krnl::RESULT krnl::vmm::ADDRSPACE::create(krnl::vmm::ADDRSPACE **addrspace_out, void *virt_base, long size_bytes, bool is_user) {
    krnl::hal::ADDRSPACE *hal_addrspace = NULL;
    krnl::vmm::ADDRSPACE *addrspace = NULL;
    krnl::vmm::OBJ *obj = NULL;
    krnl::RESULT res = krnl::hal::mmu_create_addrspace(&hal_addrspace, virt_base, size_bytes / krnl::hal::mmu_page_size, is_user);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    addrspace = new (NOTHROW) krnl::vmm::ADDRSPACE();
    if (addrspace == NULL) {
        res = krnl::RESULT_ERR_NOT_ENOUGH_MEM;
        goto out;
    }
    addrspace->hal_addrspace = hal_addrspace;
    hal_addrspace = NULL;
    addrspace->is_user = is_user;
    obj = new (NOTHROW) krnl::vmm::OBJ(krnl::PHYS_PTR(0), *addrspace, virt_base, size_bytes, krnl::VMM_MAP_FLAG_NONE);
    if (obj == NULL) {
        res = krnl::RESULT_ERR_NOT_ENOUGH_MEM;
        goto out;
    }
    res = addrspace->add_avail_obj(*obj);
    delete obj;
    obj = NULL;
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    *addrspace_out = addrspace;
    res = krnl::RESULT_OK;
out:
    if (res != krnl::RESULT_OK) {
        delete obj;
        if (hal_addrspace != NULL) {
            krnl::hal::mmu_delete_addrspace(hal_addrspace);
        }
        delete addrspace;
    }
    return res;
}
void krnl::vmm::ADDRSPACE::snapshot_current_page_tables(void) {
    krnl::hal::mmu_snapshot_current_to_addrspace(*this->hal_addrspace);
}
void krnl::vmm::ADDRSPACE::load_page_tables(void) {
    enter_critical_section();
    krnl::hal::mmu_load_from_addrspace(*this->hal_addrspace);
    leave_critical_section();
}
krnl::RESULT krnl::vmm::ADDRSPACE::take_avail_obj(krnl::vmm::OBJ **obj_out, krnl::vmm::OBJ &obj) {
    krnl::vmm::OBJ *new_obj = new (NOTHROW) krnl::vmm::OBJ;
    if (new_obj == NULL) {
        return krnl::RESULT_ERR_NOT_ENOUGH_MEM;
    }
    *new_obj = obj;
    *obj_out = new_obj;
    this->avail_objs.remove_by_item(&obj);
    return krnl::RESULT_OK;
}
krnl::RESULT krnl::vmm::ADDRSPACE::take_avail_obj_with_min_size(krnl::vmm::OBJ **obj_out, long page_count) {
    tb_assert(0 < page_count);
    for (long i = 0; i < this->avail_objs.len(); i++) {
        krnl::vmm::OBJ *avail_obj = &this->avail_objs[i];
        long avail_obj_page_count = tb::size_to_blocks(avail_obj->size_bytes, krnl::hal::mmu_page_size);
        if (page_count <= avail_obj_page_count) {
            return this->take_avail_obj(obj_out, *avail_obj);
        }
    }
    return krnl::RESULT_ERR_NOT_ENOUGH_MEM;
}
krnl::RESULT krnl::vmm::ADDRSPACE::take_avail_obj_containing_range(krnl::vmm::OBJ **obj_out, uintptr_t start_addr, uintptr_t end_addr) {
    for (long i = 0; i < this->avail_objs.len(); i++) {
        krnl::vmm::OBJ *avail_obj = &this->avail_objs[i];
        uintptr_t obj_start_addr = (uintptr_t)avail_obj->virt_base;
        uintptr_t obj_end_addr = (uintptr_t)avail_obj->virt_base + avail_obj->size_bytes - 1;
        if ((obj_start_addr <= start_addr) && (start_addr <= obj_end_addr) && (obj_start_addr <= end_addr) && (end_addr <= obj_end_addr)) {
            return this->take_avail_obj(obj_out, *avail_obj);
        }
    }
    return krnl::RESULT_ERR_NOT_ENOUGH_MEM;
}
krnl::RESULT krnl::vmm::ADDRSPACE::add_avail_obj(krnl::vmm::OBJ &obj) {
    uintptr_t new_start = (uintptr_t)obj.virt_base;
    long new_size = (uintptr_t)obj.size_bytes;
    tb_assert(0 < new_size);
    tb_assert(tb::is_aligned(new_size, krnl::hal::mmu_page_size));
    uintptr_t new_end = new_start + new_size - 1;

    // Verify that it doesn't overlap with existing objects, and find sorted position to insert to.
    long insert_pos = this->avail_objs.len();
    for (long i = 0; i < this->avail_objs.len(); i++) {
        krnl::vmm::OBJ *old_obj = &this->avail_objs[i];
        uintptr_t old_start = (uintptr_t)old_obj->virt_base;
        uintptr_t old_end = old_start + old_obj->size_bytes - 1;
        tb_assert(new_end < old_start || old_end < new_start);
        if (insert_pos == this->avail_objs.len() && new_start < old_start) {
            insert_pos = i;
        }
    }
    return this->avail_objs.insert(&obj, insert_pos);
}
void krnl::vmm::ADDRSPACE::remove_avail_obj_at(void *virt_base) {
    for (long i = 0; i < this->avail_objs.len(); i++) {
        if (this->avail_objs[i].virt_base == virt_base) {
            this->avail_objs.remove_by_idx(i);
            return;
        }
    }
    tb_assert(!"available object was not found");
}
krnl::vmm::UNCOMMITTED_OBJ *krnl::vmm::ADDRSPACE::find_uncommitted_obj_containing(uintptr_t virt_addr) {
    uintptr_t page_base = tb::align_down(virt_addr, krnl::hal::mmu_page_size);
    for (long i = 0; i < this->uncommitted_objs.len(); i++) {
        krnl::vmm::UNCOMMITTED_OBJ *uncommitted_obj = &this->uncommitted_objs[i];
        uintptr_t uncommitted_obj_start = (uintptr_t)uncommitted_obj->virt_obj->virt_base;
        uintptr_t uncommitted_obj_end = uncommitted_obj_start + uncommitted_obj->virt_obj->size_bytes - 1;
        if ((uncommitted_obj_start <= page_base) && (page_base <= uncommitted_obj_end)) {
            return uncommitted_obj;
        }
    }
    return NULL;
}

//==========================================================================*===

krnl::vmm::ADDRSPACE *krnl::vmm::kernel_addrspace(void) {
    enter_critical_section();
    if (s_kernel_addrspace == NULL) {
        void *kernel_start = krnl::hal::mmu_kernel_vm_start();
        long kernel_size = (uintptr_t)krnl::hal::mmu_kernel_vm_end() - (uintptr_t)kernel_start + 1;
        krnl::vmm::ADDRSPACE *as;
        tb_assert(krnl::vmm::ADDRSPACE::create(&as, kernel_start, kernel_size, false) == krnl::RESULT_OK);
        s_kernel_addrspace = as;
    }
    leave_critical_section();
    return s_kernel_addrspace;
}
krnl::vmm::ADDRSPACE *krnl::vmm::current_user_addrspace(void) {
    return s_current_user_addrspace;
}
void krnl::vmm::switch_to_user_addrspace(krnl::vmm::ADDRSPACE &addrspace) {
    enter_critical_section();
    if (s_current_user_addrspace != NULL) {
        s_current_user_addrspace->snapshot_current_page_tables();
    }
    addrspace.load_page_tables();
    s_current_user_addrspace = &addrspace;
    leave_critical_section();
}
krnl::vmm::ADDRSPACE *krnl::vmm::addrspace_containing(void *virt_addr) {
    krnl::vmm::ADDRSPACE *res;
    enter_critical_section();
    if (((uintptr_t)krnl::hal::mmu_kernel_vm_start() <= (uintptr_t)virt_addr) && ((uintptr_t)virt_addr <= (uintptr_t)krnl::hal::mmu_kernel_vm_end())) {
        // Kernel VM
        res = krnl::vmm::kernel_addrspace();
    } else if ((uintptr_t)virt_addr < (uintptr_t)krnl::hal::mmu_kernel_space_base()) {
        // Userspace address
        res = s_current_user_addrspace;
    } else {
        // Kernel image, scratch page, etc...
        res = NULL;
    }
    leave_critical_section();
    return res;
}
void *krnl::vmm::map_unaligned_phys_range(krnl::PHYS_PTR phys_base, long size) {
    krnl::vmm::OBJ *obj;
    void *ptr = krnl::vmm::kernel_addrspace()->map_unaligned(
        &obj,
        phys_base,
        size,
        krnl::VMM_MAP_FLAG_WRITE);
    tb_assert(ptr != NULL);
    return ptr;
}
krnl::RESULT krnl::vmm::ADDRSPACE::alloc_obj(krnl::vmm::OBJ **obj_out, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags) {
    enter_critical_section();
    krnl::RESULT res;
    tb_assert(0 < size);
    long page_count = tb::size_to_blocks(size, krnl::hal::mmu_page_size);
    long new_size = page_count * krnl::hal::mmu_page_size;
    if (!is_vmm_no_phys(phys_base)) {
        tb_assert(phys_base.phys_addr % krnl::hal::mmu_page_size == 0);
    }
    krnl::vmm::OBJ *new_obj = NULL;
    krnl::vmm::OBJ *old_obj = NULL;
    krnl::vmm::UNCOMMITTED_OBJ uncommitted_obj = {};
    krnl::vmm::OBJ orig_obj_copy;

    new_obj = new (NOTHROW) krnl::vmm::OBJ(phys_base, *this, NULL, 0, flags);
    if (new_obj == NULL) {
        res = krnl::RESULT_ERR_NOT_ENOUGH_MEM;
        goto out;
    }
    res = create_uncommitted_obj(&uncommitted_obj, new_obj, page_count);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    res = this->take_avail_obj_with_min_size(&old_obj, page_count);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    orig_obj_copy = *old_obj;
    new_obj->virt_base = old_obj->virt_base;
    new_obj->size_bytes = new_size;
    // Try to shrink the existing object.
    res = old_obj->shrink_at_start(new_size);
    if (res != krnl::RESULT_OK) {
        *old_obj = orig_obj_copy;
        this->add_avail_obj(*old_obj);
        goto out;
    }
    if (old_obj->size_bytes != 0) {
        // If we can(and resulting size is non-zero), add it back to list (otherwise we drop this object).
        res = this->add_avail_obj(*old_obj);
        if (res != krnl::RESULT_OK) {
            *old_obj = orig_obj_copy;
            this->add_avail_obj(*old_obj);
            goto out;
        }
    }
    res = this->uncommitted_objs.push(&uncommitted_obj);
    if (res != krnl::RESULT_OK) {
        if (old_obj->size_bytes != 0) {
            this->remove_avail_obj_at(old_obj->virt_base);
        }
        *old_obj = orig_obj_copy;
        this->add_avail_obj(*old_obj);
        goto out;
    }
    res = this->allocated_objs.push(&new_obj);
    if (res != krnl::RESULT_OK) {
        this->uncommitted_objs.pop();
        if (old_obj->size_bytes != 0) {
            this->remove_avail_obj_at(old_obj->virt_base);
        }
        *old_obj = orig_obj_copy;
        this->add_avail_obj(*old_obj);
        goto out;
    }
    res = krnl::RESULT_OK;
out:
    delete old_obj;
    if (res != krnl::RESULT_OK) {
        delete new_obj;
        free_uncommitted_obj_bitmap(&uncommitted_obj);
    } else {
        *obj_out = new_obj;
    }
    leave_critical_section();
    return res;
}
krnl::RESULT krnl::vmm::ADDRSPACE::alloc_obj_at(krnl::vmm::OBJ **obj_out, void *virt_base, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags) {
    enter_critical_section();
    krnl::RESULT res;
    tb_assert(0 < size);
    long page_count = tb::size_to_blocks(size, krnl::hal::mmu_page_size);
    long new_size = page_count * krnl::hal::mmu_page_size;
    if (!is_vmm_no_phys(phys_base)) {
        tb_assert(phys_base.phys_addr % krnl::hal::mmu_page_size == 0);
    }
    tb_assert(tb::is_aligned((uintptr_t)virt_base, krnl::hal::mmu_page_size));
    uintptr_t end_addr = (uintptr_t)virt_base + new_size - 1;
    krnl::vmm::OBJ *new_obj = NULL, *right_remainder_obj = NULL;
    krnl::vmm::OBJ *first_remainder_obj = NULL;
    krnl::vmm::UNCOMMITTED_OBJ uncommitted_obj = {};
    krnl::vmm::OBJ orig_obj_copy;
    uintptr_t old_end = 0;
    uintptr_t old_start = 0;
    bool has_left_remainder = false;
    bool has_right_remainder = false;

    new_obj = new (NOTHROW) krnl::vmm::OBJ(phys_base, *this, NULL, 0, flags);
    if (new_obj == NULL) {
        res = krnl::RESULT_ERR_NOT_ENOUGH_MEM;
        goto out;
    }
    right_remainder_obj = new (NOTHROW) krnl::vmm::OBJ(phys_base, *this, NULL, 0, flags);
    if (right_remainder_obj == NULL) {
        res = krnl::RESULT_ERR_NOT_ENOUGH_MEM;
        goto out;
    }
    res = create_uncommitted_obj(&uncommitted_obj, new_obj, page_count);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    res = this->take_avail_obj_containing_range(&first_remainder_obj, (uintptr_t)virt_base, end_addr);
    if (res != krnl::RESULT_OK) {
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
        res = first_remainder_obj->set_inclusive_end_addr((void *)((uintptr_t)virt_base - 1));
        tb_assert(res == krnl::RESULT_OK);
    }
    if (has_left_remainder && has_right_remainder) {
        right_remainder_obj->virt_base = (void *)(end_addr + 1);
        right_remainder_obj->map_flags = orig_obj_copy.map_flags;
        res = right_remainder_obj->set_inclusive_end_addr((void *)old_end);
        tb_assert(res == krnl::RESULT_OK);
    } else if (has_right_remainder) {
        first_remainder_obj->virt_base = (void *)(end_addr + 1);
        res = first_remainder_obj->set_inclusive_end_addr((void *)old_end);
        tb_assert(res == krnl::RESULT_OK);
    }
    if (has_left_remainder || has_right_remainder) {
        res = this->add_avail_obj(*first_remainder_obj);
        if (res != krnl::RESULT_OK) {
            *first_remainder_obj = orig_obj_copy;
            this->add_avail_obj(*first_remainder_obj);
            goto out;
        }
    }
    if (has_left_remainder && has_right_remainder) {
        res = this->add_avail_obj(*right_remainder_obj);
        if (res != krnl::RESULT_OK) {
            this->remove_avail_obj_at(first_remainder_obj->virt_base);
            *first_remainder_obj = orig_obj_copy;
            this->add_avail_obj(*first_remainder_obj);
            goto out;
        }
    }
    res = this->uncommitted_objs.push(&uncommitted_obj);
    if (res != krnl::RESULT_OK) {
        if (has_left_remainder || has_right_remainder) {
            this->remove_avail_obj_at(first_remainder_obj->virt_base);
        }
        if (has_left_remainder && has_right_remainder) {
            this->remove_avail_obj_at(right_remainder_obj->virt_base);
        }
        *first_remainder_obj = orig_obj_copy;
        this->add_avail_obj(*first_remainder_obj);
        goto out;
    }
    res = this->allocated_objs.push(&new_obj);
    if (res != krnl::RESULT_OK) {
        this->uncommitted_objs.pop();
        if (has_left_remainder || has_right_remainder) {
            this->remove_avail_obj_at(first_remainder_obj->virt_base);
        }
        if (has_left_remainder && has_right_remainder) {
            this->remove_avail_obj_at(right_remainder_obj->virt_base);
        }
        *first_remainder_obj = orig_obj_copy;
        this->add_avail_obj(*first_remainder_obj);
        goto out;
    }
    res = krnl::RESULT_OK;
out:
    delete first_remainder_obj;
    delete right_remainder_obj;
    if (res != krnl::RESULT_OK) {
        delete new_obj;
        free_uncommitted_obj_bitmap(&uncommitted_obj);
    } else {
        *obj_out = new_obj;
    }
    leave_critical_section();
    return res;
}
void krnl::vmm::OBJ::release(void) {
    enter_critical_section();
    krnl::vmm::UNCOMMITTED_OBJ *uncommitted_obj = this->addrspace->find_uncommitted_obj_containing((uintptr_t)this->virt_base);

    krnl::vmm::ADDRSPACE *old_addrspace = s_current_user_addrspace;
    bool switched_addrspace = false;
    long page_count = this->size_bytes / krnl::hal::mmu_page_size;
    for (long page_idx = 0; page_idx < page_count; page_idx++) {
        if (uncommitted_obj != NULL && uncommitted_obj->is_page_uncommitted(page_idx)) {
            continue;
        }
        if (old_addrspace == NULL) {
            old_addrspace = krnl::vmm::kernel_addrspace();
        }
        if (!switched_addrspace && this->addrspace != old_addrspace) {
            krnl::vmm::switch_to_user_addrspace(*this->addrspace);
            switched_addrspace = true;
        }

        void *virt_page_addr = (void *)((uintptr_t)this->virt_base + (page_idx * krnl::hal::mmu_page_size));
        krnl::PHYS_PTR phys_ptr = 0;
        krnl::RESULT res = krnl::hal::mmu_virt_to_phys(&phys_ptr, virt_page_addr);
        tb_assert(res == krnl::RESULT_OK);
        res = krnl::hal::mmu_unmap(virt_page_addr, 1);
        tb_assert(res == krnl::RESULT_OK);
        if (is_vmm_no_phys(this->phys_base)) {
            krnl::pmm::ALLOCATED_PAGE_INFO page_alloc(phys_ptr, 1);
            page_alloc.release();
        }
    }
    if (uncommitted_obj != NULL) {
        free_uncommitted_obj_bitmap(uncommitted_obj);
        this->addrspace->uncommitted_objs.remove_by_item(uncommitted_obj);
    }
    if (switched_addrspace) {
        krnl::vmm::switch_to_user_addrspace(*old_addrspace);
    }
    // Return object back to the tree
    this->addrspace->add_avail_obj(*this);
    bool found_obj = false;
    for (long i = 0; i < this->addrspace->allocated_objs.len(); i++) {
        if (this->addrspace->allocated_objs[i] == this) {
            this->addrspace->allocated_objs.remove_by_idx(i);
            found_obj = true;
            break;
        }
    }
    tb_assert(found_obj);
    delete this;
    leave_critical_section();
}
krnl::RESULT krnl::vmm::ADDRSPACE::alloc_at(krnl::vmm::OBJ **obj_out, void *virt_base, long size, krnl::VMM_MAP_FLAGS flags) {
    return this->alloc_obj_at(obj_out, virt_base, krnl::vmm::OBJ_NO_PHYS, size, flags);
}
krnl::RESULT krnl::vmm::ADDRSPACE::alloc(krnl::vmm::OBJ **obj_out, long size, krnl::VMM_MAP_FLAGS flags) {
    return this->alloc_obj(obj_out, krnl::vmm::OBJ_NO_PHYS, size, flags);
}
krnl::RESULT krnl::vmm::ADDRSPACE::map(krnl::vmm::OBJ **obj_out, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags) {
    return this->alloc_obj(obj_out, phys_base, size, flags);
}
krnl::RESULT krnl::vmm::ADDRSPACE::map_at(krnl::vmm::OBJ **obj_out, void *virt_base, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags) {
    return this->alloc_obj_at(obj_out, virt_base, phys_base, size, flags);
}
void *krnl::vmm::ADDRSPACE::map_unaligned(krnl::vmm::OBJ **obj_out, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags) {
    uintptr_t offset = (uintptr_t)phys_base.phys_addr % krnl::hal::mmu_page_size;
    krnl::PHYS_PTR page_base = phys_base.phys_addr - offset;
    long actual_size = size + offset;

    krnl::RESULT res = this->map(obj_out, page_base, actual_size, flags);
    if (res != krnl::RESULT_OK) {
        return NULL;
    }
    return (void *)((uintptr_t)(*obj_out)->virt_base + offset);
}
void *krnl::vmm::ADDRSPACE::map_unaligned_at(krnl::vmm::OBJ **obj_out, void *virt_base, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags) {
    uintptr_t offset = (uintptr_t)phys_base.phys_addr % krnl::hal::mmu_page_size;
    krnl::PHYS_PTR page_base = phys_base.phys_addr - offset;
    long actual_size = size + offset;

    krnl::RESULT res = this->map_at(obj_out, virt_base, page_base, actual_size, flags);
    if (res != krnl::RESULT_OK) {
        return NULL;
    }
    return (void *)((uintptr_t)(*obj_out)->virt_base + offset);
}

static void real_page_fault(krnl::hal::TRAP_FRAME *frame) {
    krnl::hal::stacktrace_for_trap_frame(*frame);
    krnl::panic("fatal memory access fault");
}
static void page_not_present(krnl::hal::TRAP_FRAME *frame, bool was_write, void *faulting_virt_addr) {
    msg(
        "NON-PRESENT PAGE: attempted to %s on page at %#08lx",
        was_write ? "write" : "read",
        (unsigned long)faulting_virt_addr);
    real_page_fault(frame);
}
void krnl::vmm::page_fault(void *faulting_virt_addr, bool was_present, bool was_write, bool was_user, krnl::hal::TRAP_FRAME &frame) {
    krnl::PHYS_PTR translated_unused = 0;
    void *page_base = (void *)tb::align_down((uintptr_t)faulting_virt_addr, krnl::hal::mmu_page_size);
    // Is it valid address? ================================================
    if (krnl::hal::mmu_check_access_and_translate(
            &translated_unused,
            faulting_virt_addr,
            (was_write ? krnl::VMM_MAP_FLAG_WRITE : krnl::VMM_MAP_FLAG_NONE) | (was_user ? krnl::VMM_MAP_FLAG_USER : krnl::VMM_MAP_FLAG_NONE)) == krnl::RESULT_OK) {
        // It's a valid access, but TLB was out of sync.
        krnl::hal::cpu_flush_tlb();
        return;
    }
    if (was_present) {
        msg("ACCESS VIOLATION: attempted to %s on page at %#08lx\n",
            was_write ? "write" : "read",
            (unsigned long)faulting_virt_addr);
        real_page_fault(&frame);
        return;
    }
    if (page_base == NULL) {
        msg("NULL DEREFERENCE: attempted to %s on page at %#08lx\n",
            was_write ? "write" : "read",
            (unsigned long)faulting_virt_addr);
        real_page_fault(&frame);
        return;
    }

    // See if it's an uncommitted object ===================================
    krnl::vmm::ADDRSPACE *addrspace = krnl::vmm::addrspace_containing(page_base);
    if (addrspace == NULL) {
        // We don't know what this address is.
        page_not_present(&frame, was_write, faulting_virt_addr);
        return;
    };

    krnl::vmm::UNCOMMITTED_OBJ *uncommitted_obj = addrspace->find_uncommitted_obj_containing((uintptr_t)faulting_virt_addr);
    if (uncommitted_obj == NULL) {
        // Not part of an uncommitted object.
        page_not_present(&frame, was_write, faulting_virt_addr);
        return;
    }
    long page_idx = ((uintptr_t)page_base - (uintptr_t)uncommitted_obj->virt_obj->virt_base) / krnl::hal::mmu_page_size;
    // It is an uncommitted object =========================================
    tb_assert(uncommitted_obj->is_page_uncommitted(page_idx));
    krnl::PHYS_PTR phys_ptr = 0;
    bool allocated_phys = false;
    if (!is_vmm_no_phys(uncommitted_obj->virt_obj->phys_base)) {
        phys_ptr.phys_addr = uncommitted_obj->virt_obj->phys_base.phys_addr + (page_idx * krnl::hal::mmu_page_size);
    } else {
        krnl::pmm::ALLOCATED_PAGE_INFO alloc_info(krnl::PHYS_PTR(0), 0);
        krnl::RESULT res = krnl::pmm::alloc(&alloc_info, 1);
        if (res != krnl::RESULT_OK) {
            msg("Out of memory: unable to commit page at %#08lx (%s)", (unsigned long)page_base, krnl::strerror(res));
            real_page_fault(&frame);
            return;
        }
        phys_ptr = alloc_info.phys_base;
        allocated_phys = true;
    };
    krnl::RESULT res = krnl::hal::mmu_map(page_base, phys_ptr, 1, uncommitted_obj->virt_obj->map_flags | (uncommitted_obj->virt_obj->addrspace->is_user ? krnl::VMM_MAP_FLAG_USER : krnl::VMM_MAP_FLAG_NONE));
    if (res != krnl::RESULT_OK) {
        if (allocated_phys) {
            krnl::pmm::ALLOCATED_PAGE_INFO alloc_info(phys_ptr, 1);
            alloc_info.release();
        }
        msg("Unable to map page at %#08lx (%s)", (unsigned long)page_base, krnl::strerror(res));
        real_page_fault(&frame);
        return;
    }
    uncommitted_obj->mark_page_committed(page_idx);
    bool has_uncommitted = uncommitted_obj->has_uncommitted_pages();
    if (!has_uncommitted) {
        krnl::vmm::ADDRSPACE *addrspace = uncommitted_obj->virt_obj->addrspace;
        free_uncommitted_obj_bitmap(uncommitted_obj);
        addrspace->uncommitted_objs.remove_by_item(uncommitted_obj);
    }
}
void krnl::vmm::show(void) {
    krnl::vmm::ADDRSPACE *kas = krnl::vmm::kernel_addrspace();
    tb_printf("# Virtual memory information (Kernel address space)\n");
    tb_printf("\n");
    tb_printf("1. Unallocated virtual memory regions\n");
    tb_printf("| OBJECT     | BASE       | SIZE       | PAGES   |\n");
    tb_printf("+------------+------------+------------+---------+\n");
    for (long i = 0; i < kas->avail_objs.len(); i++) {
        krnl::vmm::OBJ *obj = &kas->avail_objs[i];
        tb_printf(
            "| %#10lx | %#10lx | %7ldKiB | %7ld |\n",
            (long)obj,
            (long)obj->virt_base,
            (obj->size_bytes) / 1024,
            (obj->size_bytes / krnl::hal::mmu_page_size));
    }
    tb_printf("\n");
    tb_printf("2. Allocated virtual memory regions\n");
    tb_printf("| OBJECT     | PHYS-BASE  | VIRT-BASE  | SIZE       | PAGES   | FLAGS |\n");
    tb_printf("+------------+------------+------------+------------+---------+-------+\n");
    for (long i = 0; i < kas->allocated_objs.len(); i++) {
        krnl::vmm::OBJ *obj = kas->allocated_objs[i];
        tb_printf("| %#10lx ", (long)obj);
        if (obj->phys_base.phys_addr != krnl::vmm::OBJ_NO_PHYS.phys_addr) {
            tb_printf("| %#10lx ", (long)obj->phys_base.phys_addr);
        } else {
            tb_printf("| N/A        ");
        }
        tb_printf(
            "| %#10lx | %7ldKiB | %7ld | ",
            (long)obj->virt_base,
            obj->size_bytes / 1024,
            (obj->size_bytes / krnl::hal::mmu_page_size));
        tb_printf("%s", obj->map_flags & krnl::VMM_MAP_FLAG_WRITE ? "W" : "-");
        tb_printf("    |\n");
    }
    tb_printf("\n");
    tb_printf("3. Uncommited virtual memory regions\n");
    tb_printf("| PHYS-BASE  | VIRT-BASE  | SIZE       | PAGES   | UNCOMMITED PAGES    | FLAGS |\n");
    tb_printf("+------------+------------+------------+---------+---------------------+-------+\n");
    for (long i = 0; i < kas->uncommitted_objs.len(); i++) {
        krnl::vmm::UNCOMMITTED_OBJ *uncommitted_obj = &kas->uncommitted_objs[i];
        krnl::vmm::OBJ *obj = uncommitted_obj->virt_obj;
        long uncommitted_count = uncommitted_obj->uncommitted_count();
        if (obj->phys_base.phys_addr != krnl::vmm::OBJ_NO_PHYS.phys_addr) {
            tb_printf("| %#10lx ", (long)obj->phys_base.phys_addr);
        } else {
            tb_printf("| N/A        ");
        }
        tb_printf(
            "| %#10lx | %7ldKiB | %7ld | %7ld(%7ldKiB) | ",
            (long)obj->virt_base,
            obj->size_bytes / 1024,
            (obj->size_bytes / krnl::hal::mmu_page_size),
            uncommitted_count,
            (uncommitted_count * krnl::hal::mmu_page_size) / 1024);
        tb_printf("%s", obj->map_flags & krnl::VMM_MAP_FLAG_WRITE ? "W" : "-");
        tb_printf("    |\n");
    }
    tb_printf("\n");
    tb_printf("FLAGS: W=Write\n");
}

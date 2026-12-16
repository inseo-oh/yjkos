/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef INCLUDE_KERNEL_MEM_VMM_HH__
#define INCLUDE_KERNEL_MEM_VMM_HH__
#include <kernel/hal.hh>
#include <kernel/mem/vmmflag.hh>
#include <kernel/phys.hh>
#include <kernel/result.hh>
#include <stdbool.h>
#include <stddef.h>
#include <toolbox/bitmap.hh>
#include <vector.hh>

namespace krnl {

struct VMM_ADDRSPACE;

static const krnl::PHYS_PTR VMM_OBJ_NO_PHYS = krnl::PHYS_PTR(0xffffffff);

struct VMM_OBJ {
    krnl::PHYS_PTR phys_base;
    krnl::VMM_ADDRSPACE *addrspace;
    void *virt_base;
    long size_bytes;
    krnl::VMM_MAP_FLAGS map_flags;

    VMM_OBJ()
        : phys_base(VMM_OBJ_NO_PHYS), addrspace(NULL), virt_base(NULL), size_bytes(0), map_flags(krnl::VMM_MAP_FLAG_NONE) {}

    VMM_OBJ(krnl::PHYS_PTR phys_base, krnl::VMM_ADDRSPACE &addrspace, void *virt_base, long size_bytes, krnl::VMM_MAP_FLAGS flags)
        : phys_base(phys_base), addrspace(&addrspace), virt_base(virt_base), size_bytes(size_bytes), map_flags(flags) {}

    krnl::RESULT shrink_at_start(long bytes_to_remove);

    krnl::RESULT set_inclusive_end_addr(void *inclusive_end_addr);

    void release(void);
};

struct UNCOMMITTED_OBJ {
    VMM_OBJ *virt_obj;
    tb::BITMAP bitmap;

    bool is_page_uncommitted(long page_idx) const;

    void mark_page_committed(long page_idx);

    bool has_uncommitted_pages(void) const;

    long uncommitted_count(void) const;
};

struct VMM_ADDRSPACE {
    krnl::hal::ADDRSPACE *hal_addrspace;
    tb::VECTOR<VMM_OBJ> avail_objs;
    tb::VECTOR<VMM_OBJ *> allocated_objs;
    tb::VECTOR<UNCOMMITTED_OBJ> uncommitted_objs;
    bool is_user;

    VMM_ADDRSPACE()
        : hal_addrspace(NULL), avail_objs(), allocated_objs(), uncommitted_objs(), is_user(false) {}

    static krnl::RESULT create(krnl::VMM_ADDRSPACE **addrspace_out, void *virt_base, long size_bytes, bool is_user);

    ~VMM_ADDRSPACE();

    void snapshot_current_page_tables(void);

    void load_page_tables(void);

    krnl::RESULT add_avail_obj(krnl::VMM_OBJ &obj);

    krnl::RESULT take_avail_obj(krnl::VMM_OBJ **obj_out, krnl::VMM_OBJ &obj);

    krnl::RESULT take_avail_obj_with_min_size(krnl::VMM_OBJ **obj_out, long page_count);

    krnl::RESULT take_avail_obj_containing_range(krnl::VMM_OBJ **obj_out, uintptr_t start_addr, uintptr_t end_addr);

    void remove_avail_obj_at(void *virt_base);

    krnl::UNCOMMITTED_OBJ *find_uncommitted_obj_containing(uintptr_t virt_addr);

    krnl::RESULT alloc_obj(VMM_OBJ **obj_out, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags);

    krnl::RESULT alloc_obj_at(VMM_OBJ **obj_out, void *virt_base, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags);

    krnl::RESULT alloc(VMM_OBJ **obj_out, long size, krnl::VMM_MAP_FLAGS flags);
    krnl::RESULT alloc_at(VMM_OBJ **obj_out, void *virt_base, long size, krnl::VMM_MAP_FLAGS flags);
    krnl::RESULT map(VMM_OBJ **obj_out, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags);
    krnl::RESULT map_at(VMM_OBJ **obj_out, void *virt_base, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags);

    void *map_unaligned(VMM_OBJ **obj_out, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags);
    void *map_unaligned_at(VMM_OBJ **obj_out, void *virt_base, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags);
};

#ifdef YJKERNEL_SOURCE

namespace vmm {

krnl::VMM_ADDRSPACE *kernel_addrspace(void);
krnl::VMM_ADDRSPACE *current_user_addrspace(void);

void switch_to_user_addrspace(krnl::VMM_ADDRSPACE &addrspace);

krnl::VMM_ADDRSPACE *addrspace_containing(void *virt_addr);

void *map_unaligned_phys_range(krnl::PHYS_PTR phys_base, long size);

void page_fault(void *faulting_virt_addr, bool was_present, bool was_write, bool was_user, krnl::hal::TRAP_FRAME &frame);

void show(void);

} // namespace vmm
#endif

} // namespace krnl
#endif

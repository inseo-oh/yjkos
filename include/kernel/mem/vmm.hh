// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#ifndef INCLUDE_KERNEL_MEM_HH__
#define INCLUDE_KERNEL_MEM_HH__
#include <kernel/hal.hh>
#include <kernel/mem/vmmflag.hh>
#include <kernel/phys.hh>
#include <kernel/result.hh>
#include <stdbool.h>
#include <stddef.h>
#include <toolbox/bitmap.hh>
#include <vector.hh>

namespace krnl {

namespace vmm {

struct ADDRSPACE;

static const PHYS_PTR OBJ_NO_PHYS = PHYS_PTR(0xffffffff);

struct OBJ {
    PHYS_PTR phys_base;
    ADDRSPACE *addrspace;
    void *virt_base;
    long size_bytes;
    VMM_MAP_FLAGS map_flags;

    OBJ()
        : phys_base(OBJ_NO_PHYS), addrspace(NULL), virt_base(NULL), size_bytes(0), map_flags(VMM_MAP_FLAG_NONE) {}
    OBJ(PHYS_PTR phys_base, ADDRSPACE &addrspace, void *virt_base, long size_bytes, VMM_MAP_FLAGS flags)
        : phys_base(phys_base), addrspace(&addrspace), virt_base(virt_base), size_bytes(size_bytes), map_flags(flags) {}

    RESULT shrink_at_start(long bytes_to_remove);
    RESULT set_inclusive_end_addr(void *inclusive_end_addr);
    void release(void);
};

struct UNCOMMITTED_OBJ {
    OBJ *virt_obj;
    tb::BITMAP bitmap;

    bool is_page_uncommitted(long page_idx) const;
    void mark_page_committed(long page_idx);
    bool has_uncommitted_pages(void) const;
    long uncommitted_count(void) const;
};

struct ADDRSPACE {
    hal::ADDRSPACE *hal_addrspace;
    tb::VECTOR<OBJ> avail_objs;
    tb::VECTOR<OBJ *> allocated_objs;
    tb::VECTOR<UNCOMMITTED_OBJ> uncommitted_objs;
    bool is_user;

    ADDRSPACE()
        : hal_addrspace(NULL), avail_objs(), allocated_objs(), uncommitted_objs(), is_user(false) {}
    static RESULT create(ADDRSPACE **addrspace_out, void *virt_base, long size_bytes, bool is_user);
    ~ADDRSPACE();

    void snapshot_current_page_tables(void);
    void load_page_tables(void);
    RESULT add_avail_obj(OBJ &obj);
    RESULT take_avail_obj(OBJ **obj_out, OBJ &obj);
    RESULT take_avail_obj_with_min_size(OBJ **obj_out, long page_count);
    RESULT take_avail_obj_containing_range(OBJ **obj_out, uintptr_t start_addr, uintptr_t end_addr);
    void remove_avail_obj_at(void *virt_base);
    UNCOMMITTED_OBJ *find_uncommitted_obj_containing(uintptr_t virt_addr);
    RESULT alloc_obj(OBJ **obj_out, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);
    RESULT alloc_obj_at(OBJ **obj_out, void *virt_base, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);
    RESULT alloc(OBJ **obj_out, long size, VMM_MAP_FLAGS flags);
    RESULT alloc_at(OBJ **obj_out, void *virt_base, long size, VMM_MAP_FLAGS flags);
    RESULT map(OBJ **obj_out, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);
    RESULT map_at(OBJ **obj_out, void *virt_base, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);
    void *map_unaligned(OBJ **obj_out, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);
    void *map_unaligned_at(OBJ **obj_out, void *virt_base, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);
};

#ifdef YJKERNEL_SOURCE

ADDRSPACE *kernel_addrspace(void);
ADDRSPACE *current_user_addrspace(void);
void switch_to_user_addrspace(ADDRSPACE &addrspace);
ADDRSPACE *addrspace_containing(void *virt_addr);
void *map_unaligned_phys_range(PHYS_PTR phys_base, long size);
void page_fault(void *faulting_virt_addr, bool was_present, bool was_write, bool was_user, hal::TRAP_FRAME &frame);
void show(void);

#endif

} // namespace vmm

} // namespace krnl

#endif

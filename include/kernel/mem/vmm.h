// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once

#include <kernel/phys.h>
#include <kernel/result.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/bitmap.h>
#include <vector.h>

typedef uint32_t VMM_MAP_FLAGS;
enum {
    VMM_MAP_FLAG_NONE = 0,
    VMM_MAP_FLAG_WRITE = 1 << 0,
    VMM_MAP_FLAG_USER = 1 << 1
};

typedef struct HAL_ADDRSPACE HAL_ADDRSPACE;
typedef struct HAL_TRAP_FRAME HAL_TRAP_FRAME;

typedef struct VMM_OBJ VMM_OBJ;
typedef struct VMM_UNCOMMITTED_OBJ VMM_UNCOMMITTED_OBJ;
typedef struct VMM_ADDRSPACE VMM_ADDRSPACE;

static const PHYS_PTR VMM_OBJ_NO_PHYS = {.phys_addr = 0xffffffff};

typedef struct VMM_OBJ {
    PHYS_PTR phys_base;
    VMM_ADDRSPACE *addrspace;
    void *virt_base;
    long size_bytes;
    VMM_MAP_FLAGS map_flags;
} VMM_OBJ;

typedef struct VMM_UNCOMMITTED_OBJ {
    VMM_OBJ *virt_obj;
    BITMAP bitmap;
} VMM_UNCOMMITTED_OBJ;

typedef struct VMM_ADDRSPACE {
    HAL_ADDRSPACE *hal_addrspace;
    VECTOR(VMM_OBJ) avail_objs;
    VECTOR(VMM_OBJ *) allocated_objs;
    VECTOR(VMM_UNCOMMITTED_OBJ) uncommitted_objs;
    bool is_user;
} VMM_ADDRSPACE;

void vmm_obj_init(VMM_OBJ *self);
void vmm_obj_init_with_args(VMM_OBJ *self, PHYS_PTR phys_base, VMM_ADDRSPACE *addrspace, void *virt_base, long size_bytes, VMM_MAP_FLAGS flags);
RESULT vmm_obj_shrink_at_start(VMM_OBJ *self, long bytes_to_remove);
RESULT vmm_obj_set_inclusive_end_addr(VMM_OBJ *self, void *inclusive_end_addr);
void vmm_obj_release(VMM_OBJ *self);

bool vmm_uncommitted_obj_is_page_uncommitted(VMM_UNCOMMITTED_OBJ const *self, long page_idx);
void vmm_uncommitted_obj_mark_page_committed(VMM_UNCOMMITTED_OBJ *self, long page_idx);
bool vmm_uncommitted_obj_has_uncommitted_pages(VMM_UNCOMMITTED_OBJ const *self);
long vmm_uncommitted_obj_uncommitted_count(VMM_UNCOMMITTED_OBJ const *self);

void vmm_addrspace_init(VMM_ADDRSPACE *self);
RESULT vmm_addrspace_create(VMM_ADDRSPACE **addrspace_out, void *virt_base, long size_bytes, bool is_user);
void vmm_addrspace_destroy(VMM_ADDRSPACE *self);
void vmm_addrspace_snapshot_current_page_tables(VMM_ADDRSPACE *self);
void vmm_addrspace_load_page_tables(VMM_ADDRSPACE const *self);
RESULT vmm_addrspace_add_avail_obj(VMM_ADDRSPACE *self, VMM_OBJ *obj);
RESULT vmm_addrspace_take_avail_obj(VMM_ADDRSPACE *self, VMM_OBJ **obj_out, VMM_OBJ *obj);
RESULT vmm_addrspace_take_avail_obj_with_min_size(VMM_ADDRSPACE *self, VMM_OBJ **obj_out, long page_count);
RESULT vmm_addrspace_take_avail_obj_containing_range(VMM_ADDRSPACE *self, VMM_OBJ **obj_out, uintptr_t start_addr, uintptr_t end_addr);
void vmm_addrspace_remove_avail_obj_at(VMM_ADDRSPACE *self, void *virt_base);
VMM_UNCOMMITTED_OBJ *vmm_addrspace_find_uncommitted_obj_containing(VMM_ADDRSPACE *self, uintptr_t virt_addr);
RESULT vmm_addrspace_alloc_obj(VMM_ADDRSPACE *self, VMM_OBJ **obj_out, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);
RESULT vmm_addrspace_alloc_obj_at(VMM_ADDRSPACE *self, VMM_OBJ **obj_out, void *virt_base, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);
RESULT vmm_addrspace_alloc(VMM_ADDRSPACE *self, VMM_OBJ **obj_out, long size, VMM_MAP_FLAGS flags);
RESULT vmm_addrspace_alloc_at(VMM_ADDRSPACE *self, VMM_OBJ **obj_out, void *virt_base, long size, VMM_MAP_FLAGS flags);
RESULT vmm_addrspace_map(VMM_ADDRSPACE *self, VMM_OBJ **obj_out, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);
RESULT vmm_addrspace_map_at(VMM_ADDRSPACE *self, VMM_OBJ **obj_out, void *virt_base, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);
void *vmm_addrspace_map_unaligned(VMM_ADDRSPACE *self, VMM_OBJ **obj_out, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);
void *vmm_addrspace_map_unaligned_at(VMM_ADDRSPACE *self, VMM_OBJ **obj_out, void *virt_base, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);

#ifdef YJKERNEL_SOURCE
VMM_ADDRSPACE *vmm_kernel_addrspace(void);
VMM_ADDRSPACE *vmm_current_user_addrspace(void);
void vmm_switch_to_user_addrspace(VMM_ADDRSPACE *addrspace);
VMM_ADDRSPACE *vmm_addrspace_containing(void *virt_addr);
void *vmm_map_unaligned_phys_range(PHYS_PTR phys_base, long size);
void vmm_page_fault(void *faulting_virt_addr, bool was_present, bool was_write, bool was_user, HAL_TRAP_FRAME *frame);
void vmm_show(void);
#endif

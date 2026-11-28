/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef YJKERNEL_KERNEL_MEM_H__
#define YJKERNEL_KERNEL_MEM_H__
#include <kernel/hal.h>
#include <kernel/kernel.h>
#include <toolbox.h>

/* pmm ************************************************************************/
typedef struct {
    PHYS_PTR base;
    long page_count;
} ALLOCATED_PAGE_INFO;

#ifdef YJKERNEL_SOURCE
RESULT pmm_register_mem(PHYS_PTR base, long page_count);
RESULT pmm_malloc(ALLOCATED_PAGE_INFO *alloc_out, long page_count);
void pmm_free(ALLOCATED_PAGE_INFO const *alloc);
long pmm_get_total_mem_size(void);
void pmm_show(void);
#endif

/* vmm ************************************************************************/
typedef struct vmm_addrspace VMM_ADDRSPACE;
static const PHYS_PTR VMM_OBJECT_NO_PHYS = {0xffffffff};

typedef struct {
    PHYS_PTR phys_base;
    VMM_ADDRSPACE *addrspace; /* Non-owning reference */
    void *base;
    long size;
    VMM_MAP_FLAGS flags;
} VMM_OBJECT;

typedef struct {
    VMM_OBJECT *object; /* Non-owning reference */
    TB_BITMAP bitmap;
} UNCOMMITTED_OBJECT;

struct vmm_addrspace {
    HAL_ADDRSPACE *hal_addrspace;
    VMM_OBJECT *avail_objects;
    VMM_OBJECT *allocated_objects;
    UNCOMMITTED_OBJECT *uncommitted_objects;
    long avail_objects_len;
    long allocated_objects_len;
    long uncommitted_objects_len;
    bool is_user;
};

#ifdef YJKERNEL_SOURCE
/* TODO: Do this really need to be heap allocated? */
RESULT vmm_create_addrspace(VMM_ADDRSPACE **addrspace_out, void *base, long size, bool is_user);
void vmm_delete_addrspace(VMM_ADDRSPACE *addrspace);
void vmm_snapshot_current_to_addrspace(VMM_ADDRSPACE *addrspace);
void vmm_load_from_addrspace(VMM_ADDRSPACE *addrspace);

VMM_ADDRSPACE *vmm_kernel_addrspace(void);
VMM_ADDRSPACE *vmm_current_user_addrspace(void);
void vmm_switch_to_user_addrspace(VMM_ADDRSPACE *addrspace);
VMM_ADDRSPACE *vmm_addrspace_of(void *ptr);
void *vmm_ezmap(PHYS_PTR phys_base, long size);
RESULT vmm_alloc_object(VMM_OBJECT **object_out, VMM_ADDRSPACE *addrspace, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);
RESULT vmm_alloc_object_at(VMM_OBJECT **object_out, VMM_ADDRSPACE *addrspace, void *virt_base, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);
void vmm_free(VMM_OBJECT *object);
RESULT vmm_alloc_at(VMM_OBJECT **object_out, VMM_ADDRSPACE *addrspace, void *virt_base, long size, VMM_MAP_FLAGS flags);
RESULT vmm_alloc(VMM_OBJECT **object_out, VMM_ADDRSPACE *addrspace, long size, VMM_MAP_FLAGS flags);
RESULT vmm_map(VMM_OBJECT **object_out, VMM_ADDRSPACE *addrspace, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);
RESULT vmm_map_at(VMM_OBJECT **object_out, VMM_ADDRSPACE *addrspace, void *virt_base, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);
void *vmm_map_unaligned(VMM_OBJECT **object_out, VMM_ADDRSPACE *addrspace, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);
void *vmm_map_unaligned_at(VMM_OBJECT **object_out, VMM_ADDRSPACE *addrspace, void *virt_base, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);
void vmm_page_fault(void *ptr, bool was_present, bool was_write, bool was_user, HAL_TRAP_FRAME *frame);
void vmm_show(void);

#endif

#endif
/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef YJKOS_H__
#define YJKOS_H__
#include <kernel/kernel.h>
#include <kernel/mem.h>
#include <stdint.h>

uint64_t u_page_size(void);

/* kapi ************************************************************************/
RESULT u_vmm_alloc_object(void **ptr_out, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);
RESULT u_vmm_alloc_object_at(void **ptr_out, void *virt_base, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);
void u_vmm_free(void *ptr);
RESULT u_vmm_alloc_at(void **ptr_out, void *virt_base, long size, VMM_MAP_FLAGS flags);
RESULT u_vmm_alloc(void **ptr_out, long size, VMM_MAP_FLAGS flags);
RESULT u_vmm_map(void **ptr_out, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);
RESULT u_vmm_map_at(void **ptr_out, void *virt_base, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);
void *u_vmm_map_unaligned(void **ptr_out, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);
void *u_vmm_map_unaligned_at(void **ptr_out, void *virt_base, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);

/* term ***********************************************************************/
void term_init(void);
void term_write(char const *str);
void term_flush(void);

/* umalloc ********************************************************************/
void *umalloc(long size);
void ufree(void *ptr);
void *urealloc(void *ptr, long new_size);
void *ucalloc(long size, long elements);
void *urealloc_array(void *ptr, long new_size, long new_elems);

#endif
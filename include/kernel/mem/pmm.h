// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once
#include <kernel/phys.h>
#include <kernel/result.h>

typedef struct PMM_ALLOCATED_PAGE_INFO {
    PHYS_PTR phys_base;
    long page_count;
} PMM_ALLOCATED_PAGE_INFO;

void pmm_allocated_page_info_release(PMM_ALLOCATED_PAGE_INFO const *self);

#ifdef YJKERNEL_SOURCE

RESULT pmm_register_phys_range(PHYS_PTR phys_base, long page_count);
RESULT pmm_alloc(PMM_ALLOCATED_PAGE_INFO *alloc_out, long page_count);
long pmm_get_total_phys_mem_bytes(void);
bool pmm_overlaps_registered_phys_range(PHYS_PTR phys_base, long size);
void pmm_show(void);

#endif

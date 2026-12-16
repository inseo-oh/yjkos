/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef INCLUDE_KERNEL_MEM_PMM_HH__
#define INCLUDE_KERNEL_MEM_PMM_HH__
#include <kernel/phys.hh>
#include <kernel/result.hh>

namespace krnl {

struct ALLOCATED_PAGE_INFO {
    krnl::PHYS_PTR phys_base;
    long page_count;

    ALLOCATED_PAGE_INFO(krnl::PHYS_PTR phys_base, long page_count) : phys_base(phys_base), page_count(page_count) {}

    void release(void) const;
};

#ifdef YJKERNEL_SOURCE

namespace pmm {

krnl::RESULT register_phys_range(krnl::PHYS_PTR phys_base, long page_count);

krnl::RESULT alloc(ALLOCATED_PAGE_INFO *alloc_out, long page_count);

long get_total_phys_mem_bytes(void);

bool overlaps_registered_phys_range(krnl::PHYS_PTR phys_base, long size);

void show(void);

} // namespace pmm
#endif

} // namespace krnl
#endif

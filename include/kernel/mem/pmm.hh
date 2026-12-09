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

/** Describes a physical memory allocation. */
struct ALLOCATED_PAGE_INFO {
    krnl::PHYS_PTR base; /**< Base physical address of the allocation. */
    long page_count;     /**< Number of pages in the allocation. */

    /**
     * Describes a physical allocation.
     * @param base Base physical address.
     * @param page_count Number of allocated pages.
     */
    ALLOCATED_PAGE_INFO(krnl::PHYS_PTR base, long page_count) : base(base), page_count(page_count) {}
};

#ifdef YJKERNEL_SOURCE

namespace pmm {

/**
 * Adds a physical memory range to the page allocator.
 * @param base Page-aligned base address of the range.
 * @param page_count Number of pages in the range. It must be greater than zero.
 * @return krnl::RESULT_OK on success; otherwise, an error code.
 */
krnl::RESULT register_mem(krnl::PHYS_PTR base, long page_count);

/**
 * Allocates physical pages.
 * @param alloc_out Output parameter that receives the allocation details.
 *                  The value is undefined if the operation fails.
 * @param page_count Minimum number of pages to allocate. It must be greater than zero.
 * @return krnl::RESULT_OK on success; otherwise, an error code.
 *
 * @note The allocator may return more pages than requested.
 */
krnl::RESULT malloc(ALLOCATED_PAGE_INFO *alloc_out, long page_count);

/**
 * Returns physical pages to the page allocator.
 * @param alloc Allocation returned by krnl::pmm::malloc.
 */
void free(ALLOCATED_PAGE_INFO const *alloc);

/** @return Total size, in bytes, of physical memory registered with the allocator. */
long get_total_mem_size(void);

/**
 * Checks whether a physical byte range overlaps memory managed by the allocator.
 * @param base Page or byte address at the start of the range.
 * @param size Range length in bytes. Non-positive ranges are treated as overlapping.
 * @return Whether any byte in the range belongs to a registered memory pool.
 */
bool overlaps_registered_mem(krnl::PHYS_PTR base, long size);

/** Displays physical memory pool information. */
void show(void);

} // namespace pmm
#endif

} // namespace krnl
#endif

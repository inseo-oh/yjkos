/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef YJKOS_TOOLBOX_HEAP_HH__
#define YJKOS_TOOLBOX_HEAP_HH__
#include <toolbox/base.hh>
#include <toolbox/list.hh>

namespace tb {

/** Union type aligned to 16 bytes for maximally aligned heap storage. */
union MAX_ALIGN {
    char dummy; /**< Storage used to give the union a size. */
}
#ifndef DOXYGEN
__attribute__((aligned(16)))
#endif
;

/** Heap state. Zero-initialize it, then set `page_size` and `block_size` before adding memory. */
struct HEAP {
    long page_size;        /**< Page size in bytes. */
    long block_size;       /**< Allocation block size, in bytes. */
    long free_block_count; /**< Number of free allocation blocks. */
    LIST heap_pool_list;   /**< Memory regions managed by the heap. */
    LIST alloc_list;       /**< Active heap allocations. */

    /**
     * Adds a memory region to this heap.
     * @param mem Start address of the memory region.
     * @param mem_size Size of the memory region in bytes.
     * @note `page_size` and `block_size` must be initialized before this call.
     */
    void add_mem(void *mem, long mem_size);

    /**
     * Allocates a zero-initialized block from this heap.
     * @param size Number of bytes to allocate.
     * @return Pointer to the block, or NULL if `size` is zero or allocation fails.
     */
    void *alloc(long size);

    /**
     * Frees a block allocated from this heap. A NULL pointer is ignored.
     * @param ptr Block to free.
     */
    void free(void *ptr);

    /**
     * Changes the size of a heap allocation.
     * @param ptr Allocation to resize, or NULL to allocate a new block.
     * @param new_size New size in bytes.
     * @note On success, the old block is freed and the returned pointer must be used.
     *       On failure, the original block remains allocated and unchanged.
     * @return Pointer to the resized block, or NULL if allocation fails.
     */
    void *realloc(void *ptr, long new_size);
};

namespace heap {

/**
 * Allocates storage for the global allocation operators.
 * @param size Number of bytes to allocate.
 * @return Pointer to the storage, or NULL if allocation fails.
 */
void *malloc(size_t size);

/**
 * Releases storage allocated by `malloc`.
 * @param ptr Storage to release; NULL is ignored.
 */
void free_alloc(void *ptr);

} // namespace heap

} // namespace tb

#endif

/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef YJKOS_TOOLBOX_HEAP_HH__
#define YJKOS_TOOLBOX_HEAP_HH__
#include <toolbox/base.hh>

namespace tb {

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

/**
 * Adds a memory region to a heap.
 * @param self Heap to update. Its page size and block size must be initialized.
 * @param mem Start address of the memory region.
 * @param mem_size Size of the memory region in bytes.
 */
void add_mem(HEAP *self, void *mem, long mem_size);

/**
 * Allocates a zero-initialized block from a heap.
 * @param self Heap to allocate from.
 * @param size Number of bytes to allocate.
 * @return Pointer to the block, or NULL if `size` is zero or allocation fails.
 */
void *alloc(HEAP *self, long size);

/**
 * Frees a block allocated from a heap. A NULL pointer is ignored.
 * @param self Heap that owns the block.
 * @param ptr Block to free.
 */
void free(HEAP *self, void *ptr);

/**
 * Changes the size of a heap allocation.
 * @param self Heap that owns the allocation.
 * @param ptr Allocation to resize, or NULL to allocate a new block.
 * @param new_size New size in bytes.
 * @note On success, the old block is freed and the returned pointer must be used.
 *       On failure, the original block remains allocated and unchanged.
 * @return Pointer to the resized block, or NULL if allocation fails.
 */
void *realloc(HEAP *self, void *ptr, long new_size);

} // namespace heap

} // namespace tb

#endif

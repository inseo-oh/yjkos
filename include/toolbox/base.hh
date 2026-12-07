/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef YJKOS_TOOLBOX_BASE_HH__
#define YJKOS_TOOLBOX_BASE_HH__
#include <printf-4.2.1/printf.h>
#include <stdbool.h>
#include <stddef.h>

namespace tb {

/** Restricts a pointer parameter to non-overlapping memory. */
#define TB_RESTRICT __restrict__
/** Returns the alignment requirement of `type`. */
#define TB_ALIGNOF(type) __alignof__(type)

#undef printf
/** Prints formatted text. */
#define tb_printf printf_

/** Union type aligned to 16 bytes for maximally aligned heap storage. */
union MAX_ALIGN {
    char dummy; /**< Storage used to give the union a size. */
}
#ifndef DOXYGEN
__attribute__((aligned(16)))
#endif
;

/* misc math ******************************************************************/

/**
 * Tests whether `_value` is aligned to `_align`.
 * @param _value Value to test.
 * @param _align Alignment, which must be a power of two.
 * @warning Arguments may be evaluated more than once. Do not use expressions with side effects.
 */
#define tb_is_aligned_(_value, _align) (((_value) & ((_align) - 1)) == 0)
/**
 * Rounds `_value` down to the nearest multiple of `_align`.
 * @param _value Value to round down.
 * @param _align Alignment, which must be a power of two.
 * @warning Arguments may be evaluated more than once. Do not use expressions with side effects.
 */
#define tb_align_down_(_value, _align) ((_value) - ((_value) & ((_align) - 1)))
/**
 * Rounds `_value` up to the nearest multiple of `_align`.
 * @param _value Value to round up.
 * @param _align Alignment, which must be a power of two.
 * @warning Arguments may be evaluated more than once. Do not use expressions with side effects.
 */
#define tb_align_up_(_value, _align) tb_align_down_((_value) + ((_align) - 1), (_align))
/**
 * Returns the number of `_block_size`-sized blocks needed to hold `_size` bytes.
 * @param _size Number of bytes.
 * @param _block_size Size of each block in bytes. It must be a power of two.
 * @warning Arguments may be evaluated more than once. Do not use expressions with side effects.
 */
#define tb_size_to_blocks_(_size, _block_size) (tb_align_up_((_size), (_block_size))) / (_block_size)

/** File, function, and line information for a source location. */
typedef struct {
    char const *file_name; /**< Name of the source file. */
    char const *func_name; /**< Name of the function. */
    int line;              /**< Line number in the source file. */
} SOURCE_LOCATION;

/* bitmap *********************************************************************/

/** Integer type used to store bitmap bits. */
typedef size_t BITMAP_WORD;
/** Number of bits in a BITMAP_WORD. */
static const size_t bits_per_word = sizeof(BITMAP_WORD) * 8;

/**
 * Returns the number of words needed to store `_bits` bitmap bits.
 * @param _bits Number of bits to store.
 * @warning `_bits` may be evaluated more than once. Do not use an expression with side effects.
 */
#define tb_bitmap_needed_word_count_(_bits) tb_size_to_blocks_((_bits), tb::bits_per_word)

/** Bitmap backed by a caller-provided, fixed-capacity word array. */
typedef struct {
    BITMAP_WORD *words; /**< Word array that stores the bits. */
    long words_len;     /**< Number of words in `words`. */
} BITMAP;

/** Returned by bitmap search functions when no matching bit is found. */
static const long bitmap_not_found = -1;

/* list ***********************************************************************/

/**
 * Link fields embedded in a node stored in a LIST.
 * This must be the first member of the containing node structure.
 */
typedef struct list_node_header {
    void *prev; /**< Previous node, or NULL if this is the first node. */
    void *next; /**< Next node, or NULL if this is the last node. */
} LIST_NODE_HEADER;

/** Doubly linked list of nodes that begin with a LIST_NODE_HEADER. */
typedef struct {
    void *front; /**< First node, or NULL if the list is empty. */
    void *back;  /**< Last node, or NULL if the list is empty. */
} LIST;

/* heap ***********************************************************************/

/** Heap state. Zero-initialize it, then set `page_size` and `block_size` before adding memory. */
typedef struct {
    long page_size;        /**< Page size in bytes. */
    long block_size;       /**< Allocation block size, in bytes. */
    long free_block_count; /**< Number of free allocation blocks. */
    LIST heap_pool_list;   /**< Memory regions managed by the heap. */
    LIST alloc_list;       /**< Active heap allocations. */
} HEAP;

} // namespace tb
#endif

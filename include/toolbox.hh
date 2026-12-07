/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

/**
 * @file
 * Common utility macros, data structures, and functions used by the kernel and userspace.
 */
#ifndef YJKERNEL_TOOLBOX_H__
#define YJKERNEL_TOOLBOX_H__

#ifndef __cplusplus
#include <stdbool.h>
#include <stddef.h>
/**
 * C-compatible byte copy; the source and destination ranges must not overlap.
 * @param dest Destination byte range.
 * @param src Source byte range.
 * @param n Number of bytes to copy.
 */
void tb_memcpy(void *dest, const void *src, size_t n);
/**
 * C-compatible byte fill; writes `n` copies of `c` converted to `char`.
 * @param s Byte range to fill.
 * @param c Value to write.
 * @param n Number of bytes to fill.
 */
void tb_memset(void *s, int c, size_t n);
/**
 * C-compatible byte comparison.
 * @param s1 First byte range.
 * @param s2 Second byte range.
 * @param n Number of bytes to compare.
 * @return Zero when the ranges match; otherwise, the first byte difference.
 */
int tb_memcmp(char const *s1, char const *s2, size_t n);
/**
 * C-compatible string length, excluding the terminating null byte.
 * @param s Null-terminated string.
 * @return Number of characters before the terminating null byte.
 */
size_t tb_strlen(char const *s);
/**
 * C-compatible null-terminated string comparison.
 * @param s1 First string.
 * @param s2 Second string.
 * @return Zero when equal; otherwise, the first character difference.
 */
int tb_strcmp(char const *s1, char const *s2);
/**
 * C-compatible comparison of up to `n` characters of two strings.
 * @param s1 First string.
 * @param s2 Second string.
 * @param n Maximum number of characters to compare.
 * @return Zero when the compared portions match; otherwise, the first difference.
 */
int tb_strncmp(char const *s1, char const *s2, size_t n);
#else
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

/* assert *********************************************************************/

/** @cond INTERNAL */
namespace assertion {

void fail(char const *expr, char const *file, int line);

}
/** @endcond */
/**
 * Stops execution if `expr` evaluates to false.
 * @param expr Expression to test.
 */
#define tb_assert(expr) \
    ((expr) ? (void)0 : tb::assertion::fail(#expr, __FILE__, __LINE__))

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

namespace util {

/**
 * Tests whether `value` is aligned to `align`.
 * @param value Value to test.
 * @param align Alignment, which must be a power of two.
 * @return Nonzero if `value` is aligned; otherwise, zero.
 */
static inline long is_aligned(size_t value, size_t align) {
    return tb_is_aligned_(value, align);
}
/**
 * Rounds `value` down to the nearest multiple of `align`.
 * @param value Value to round down.
 * @param align Alignment, which must be a power of two.
 * @return Rounded-down value.
 */
static inline long align_down(size_t value, size_t align) {
    return tb_align_down_(value, align);
}
/**
 * Rounds `value` up to the nearest multiple of `align`.
 * @param value Value to round up.
 * @param align Alignment, which must be a power of two.
 * @return Rounded-up value.
 */
static inline long align_up(size_t value, size_t align) {
    return tb_align_up_(value, align);
}
/**
 * Returns the number of blocks needed to hold `size` bytes.
 * @param size Number of bytes.
 * @param block_size Size of each block in bytes. It must be a power of two.
 * @return Number of blocks, rounded up to the next whole block.
 */
static inline long size_to_blocks(size_t size, size_t block_size) {
    return tb_size_to_blocks_(size, block_size);
}

/** Creates a source location from the specified file, function, and line. */
static inline SOURCE_LOCATION source_location(char const *file_name, char const *func_name, int line) {
    SOURCE_LOCATION loc = {file_name, func_name, line};
    return loc;
}

} // namespace util

/* bitmap *********************************************************************/

/** Integer type used to store bitmap bits. */
typedef size_t BITMAP_WORD;
/** Number of bits in a BITMAP_WORD. */
#define BITS_PER_WORD (sizeof(tb::BITMAP_WORD) * 8)

/**
 * Returns the number of words needed to store `_bits` bitmap bits.
 * @param _bits Number of bits to store.
 * @warning `_bits` may be evaluated more than once. Do not use an expression with side effects.
 */
#define tb_bitmap_needed_word_count_(_bits) tb_size_to_blocks_((_bits), BITS_PER_WORD)

/** Bitmap backed by a caller-provided, fixed-capacity word array. */
typedef struct {
    BITMAP_WORD *words; /**< Word array that stores the bits. */
    long words_len;     /**< Number of words in `words`. */
} BITMAP;

/** Returned by bitmap search functions when no matching bit is found. */
#define BITMAP_NOT_FOUND -1

namespace bitmap {

/**
 * Returns the number of words needed to store `bits` bitmap bits.
 * @param bits Number of bits to store.
 * @return Number of words required.
 */
static inline long needed_word_count(long bits) {
    return tb_bitmap_needed_word_count_(bits);
}

/**
 * Finds the first set bit at or after `start_pos`.
 * @param self Bitmap to search.
 * @param start_pos First bit position to examine.
 * @return Index of the first set bit, or BITMAP_NOT_FOUND if none is found.
 */
long find_first_set_bit(BITMAP const *self, long start_pos);

/**
 * Finds the last bit in the contiguous set-bit range beginning at `start_pos`.
 * @param self Bitmap to search.
 * @param start_pos First bit in the range.
 * @return Index of the last contiguous set bit, or BITMAP_NOT_FOUND if `start_pos` is not set.
 */
long find_last_contiguous_bit(BITMAP const *self, long start_pos);

/**
 * Finds the first contiguous set-bit range of at least `min_len` bits.
 * @param self Bitmap to search.
 * @param start_pos First bit position to examine.
 * @param min_len Minimum number of contiguous set bits.
 * @return Starting index of the range, or BITMAP_NOT_FOUND if no range is found.
 */
long find_set_bits(BITMAP const *self, long start_pos, long min_len);

/**
 * Returns whether all `len` bits starting at `offset` are set.
 * @param self Bitmap to examine.
 * @param offset Starting bit position.
 * @param len Number of bits to examine.
 * @return true if all bits are set; otherwise, false. A zero-length range returns false.
 */
bool are_bits_set(BITMAP const *self, long offset, long len);

/**
 * Sets `len` bits starting at `offset`. Bits beyond the bitmap are ignored.
 * @param self Bitmap to update.
 * @param offset Starting bit position.
 * @param len Number of bits to set.
 */
void set_bits(BITMAP *self, long offset, long len);

/**
 * Clears `len` bits starting at `offset`. Bits beyond the bitmap are ignored.
 * @param self Bitmap to update.
 * @param offset Starting bit position.
 * @param len Number of bits to clear.
 */
void clear_bits(BITMAP *self, long offset, long len);

/**
 * Sets the bit at `offset`. Out-of-range offsets are ignored.
 * @param self Bitmap to update.
 * @param offset Bit position to set.
 */
void set_bit(BITMAP *self, long offset);

/**
 * Clears the bit at `offset`. Out-of-range offsets are ignored.
 * @param self Bitmap to update.
 * @param offset Bit position to clear.
 */
void clear_bit(BITMAP *self, long offset);

/**
 * Returns whether the bit at `offset` is set. Returns false if `offset` is out of range.
 * @param self Bitmap to examine.
 * @param offset Bit position to examine.
 * @return true if the bit is set; otherwise, false.
 */
bool is_bit_set(BITMAP const *self, long offset);

} // namespace bitmap

/* human_size *****************************************************************/

namespace human_size {

/**
 * Converts a byte length to a value and unit suitable for display.
 * @param len_out Output parameter that receives the scaled length.
 * @param unit_out Output parameter that receives the unit string.
 * @param in_len Length in bytes to convert.
 *
 * @note Units are B, K, M, and G; values are scaled by powers of 1024.
 */
void to_readable_len(long *len_out, char const **unit_out, long in_len);

} // namespace human_size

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

namespace list {

/**
 * Inserts `node` at the front of the list.
 * @param self List to update.
 * @param node Node to insert. It must not already belong to a list.
 */
void insert_front(LIST *self, LIST_NODE_HEADER *node);

/**
 * Inserts `node` at the back of the list.
 * @param self List to update.
 * @param node Node to insert. It must not already belong to a list.
 */
void insert_back(LIST *self, LIST_NODE_HEADER *node);

/**
 * Inserts `node` after `after`.
 * @param self List to update.
 * @param after Existing node after which to insert `node`.
 * @param node Node to insert. It must not already belong to a list.
 */
void insert_after(LIST *self, LIST_NODE_HEADER *after, LIST_NODE_HEADER *node);

/**
 * Inserts `node` before `before`.
 * @param self List to update.
 * @param before Existing node before which to insert `node`.
 * @param node Node to insert. It must not already belong to a list.
 */
void insert_before(LIST *self, LIST_NODE_HEADER *before, LIST_NODE_HEADER *node);

/**
 * Removes `node` from the list and clears its link fields.
 * @param self List to update.
 * @param node Node to remove. It must belong to `self`.
 */
void remove(LIST *self, LIST_NODE_HEADER *node);

} // namespace list

/* heap ***********************************************************************/

/** Heap state. Zero-initialize it, then set `page_size` and `block_size` before adding memory. */
typedef struct {
    long page_size;        /**< Page size in bytes. */
    long block_size;       /**< Allocation block size, in bytes. */
    long free_block_count; /**< Number of free allocation blocks. */
    LIST heap_pool_list;   /**< Memory regions managed by the heap. */
    LIST alloc_list;       /**< Active heap allocations. */
} HEAP;

namespace heap {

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

/* source_location ************************************************************/

/** Creates a SOURCE_LOCATION for the current call site. */
#define tb_source_location() tb::util::source_location(__FILE__, __func__, __LINE__)

/* string *********************************************************************/

namespace string {

/**
 * Returns the length of a null-terminated string, excluding its terminator.
 * @param s String to measure.
 * @return Number of characters before the terminating null byte.
 */
size_t strlen(char const *s);

/**
 * Compares two null-terminated strings.
 * @param s1 First string.
 * @param s2 Second string.
 * @return Zero if the strings are equal; otherwise, the difference between the first mismatched characters.
 */
int strcmp(char const *s1, char const *s2);

/**
 * Compares up to `n` characters of two null-terminated strings.
 * @param s1 First string.
 * @param s2 Second string.
 * @param n Maximum number of characters to compare.
 * @return Zero if the compared characters are equal; otherwise, their difference at the first mismatch.
 */
int strncmp(char const *s1, char const *s2, size_t n);

/**
 * Finds the first occurrence of `c` in `s`, including the terminator when `c` is `\0`.
 * @param s Null-terminated string to search.
 * @param c Character to find.
 * @return Pointer to the matching character, or NULL if it is not found.
 */
char *strchr(char const *s, int c);

/**
 * Finds the last occurrence of `c` in `s`, including the terminator when `c` is `\0`.
 * @param s Null-terminated string to search.
 * @param c Character to find.
 * @return Pointer to the matching character, or NULL if it is not found.
 */
char *strrchr(char const *s, int c);

/**
 * Allocates and returns a copy of a null-terminated string.
 * @param s String to copy. It must be null-terminated.
 * @return Pointer to the copy, or NULL if allocation fails. Release it with `delete[]`.
 */
char *strdup(char const *s);

} // namespace string

namespace memory {

/**
 * Sets the first `n` bytes of `s` to `c` converted to `char`.
 * @param s Memory to set.
 * @param c Value to write to each byte.
 * @param n Number of bytes to set.
 */
void set(void *s, int c, size_t n);

/**
 * Copies `n` bytes from `src` to `dest`. The memory ranges must not overlap.
 * @param dest Destination buffer.
 * @param src Source buffer.
 * @param n Number of bytes to copy.
 */
void copy(void *TB_RESTRICT dest, const void *TB_RESTRICT src, size_t n);

/**
 * Copies `n` 32-bit words from `s2` to `s1`. The memory ranges must not overlap.
 * @param s1 Destination buffer.
 * @param s2 Source buffer.
 * @param n Number of 32-bit words to copy.
 */
void copy32(void *TB_RESTRICT s1, const void *TB_RESTRICT s2, size_t n);

/**
 * Compares the first `n` bytes of `s1` and `s2`.
 * @param s1 First memory region.
 * @param s2 Second memory region.
 * @param n Number of bytes to compare.
 * @return Zero if the regions match; otherwise, the difference at the first mismatch.
 */
int compare(char const *s1, char const *s2, size_t n);

} // namespace memory

} // namespace tb

#endif /* __cplusplus */

#endif

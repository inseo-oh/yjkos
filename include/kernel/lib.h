/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef YJKERNEL_KERNEL_LIB_H__
#define YJKERNEL_KERNEL_LIB_H__
#include <stdbool.h>
#include <stddef.h>

/* misc math ******************************************************************/

#define is_aligned_(_value, _align) (((_value) & ((_align) - 1)) == 0)
#define align_down_(_value, _align) ((_value) - ((_value) & ((_align) - 1)))
#define align_up_(_value, _align) align_down_((_value) + ((_align) - 1), (_align))
#define size_to_blocks_(_size, _block_size) (align_up_((_size), (_block_size))) / (_block_size)

static inline long is_aligned(size_t value, size_t align) {
    return is_aligned_(value, align);
}
static inline long align_down(size_t value, size_t align) {
    return align_down_(value, align);
}
static inline long align_up(size_t value, size_t align) {
    return align_up_(value, align);
}
static inline long size_to_blocks(size_t size, size_t block_size) {
    return size_to_blocks_(size, block_size);
}

/* arraylist ******************************************************************/

void remove_from_arraylist__(void *ptr, void *list, long *list_len, long item_size);
void *insert_into_arraylist__(void *ptr, long insert_idx, void *list, long *list_len, long item_size);

#define remove_from_arraylist(_ptr, _list, _list_len) remove_from_arraylist__((_ptr), (_list), (_list_len), sizeof(*(_ptr)))
#define insert_into_arraylist(_ptr, _insert_idx, _list, _list_len) insert_into_arraylist__((_ptr), (_insert_idx), (_list), (_list_len), sizeof(*(_ptr)))

/* bitmap *********************************************************************/

typedef size_t BITMAP_WORD;
#define BITS_PER_WORD (sizeof(BITMAP_WORD) * 8)

#define bitmap_needed_word_count_(_bits) size_to_blocks_((_bits), BITS_PER_WORD)
static inline long bitmap_needed_word_count(long bits) {
    return bitmap_needed_word_count_(bits);
}

typedef struct {
    BITMAP_WORD *words;
    long words_len;
} BITMAP;

#define BITMAP_NOT_FOUND -1
long bitmap_find_first_set_bit(BITMAP const *self, long start_pos);
long bitmap_find_last_contiguous_bit(BITMAP const *self, long start_pos);
long bitmap_find_set_bits(BITMAP const *self, long start_pos, long min_len);
bool bitmap_are_bits_set(BITMAP const *self, long offset, long len);
void bitmap_set_bits(BITMAP *self, long offset, long len);
void bitmap_clear_bits(BITMAP *self, long offset, long len);
void bitmap_set_bit(BITMAP *self, long offset);
void bitmap_clear_bit(BITMAP *self, long offset);
bool bitmap_is_bit_set(BITMAP const *self, long offset);

/* human_size *****************************************************************/
void to_human_readable_len(long *len_out, char const **unit_out, long in_len);

/* list ***********************************************************************/

typedef struct list_node_header {
    void *prev;
    void *next;
} LIST_NODE_HEADER;

typedef struct {
    void *front;
    void *back;
} LIST;
void list_insert_front(LIST *self, LIST_NODE_HEADER *node);
void list_insert_back(LIST *self, LIST_NODE_HEADER *node);
void list_insert_after(LIST *self, LIST_NODE_HEADER *after, LIST_NODE_HEADER *node);
void list_insert_before(LIST *self, LIST_NODE_HEADER *before, LIST_NODE_HEADER *node);
void list_remove(LIST *self, LIST_NODE_HEADER *node);

/* heap ***********************************************************************/

typedef struct {
    long page_size;
    long block_size;
    long free_block_count;
    LIST heap_pool_list; /* POOL_HEADER items (see lib_heap.c) */
    LIST alloc_list;     /* ALLOC_HEADER items (see lib_heap.c) */
} HEAP;

void heap_add_mem(HEAP *self, void *mem, long mem_size);
void *heap_alloc(HEAP *self, long size);
void heap_free(HEAP *self, void *ptr);
void *heap_realloc(HEAP *self, void *ptr, long new_size);

/* source_location ************************************************************/

typedef struct {
    char const *file_name;
    char const *func_name;
    int line;
} SOURCE_LOCATION;

static inline SOURCE_LOCATION source_location__(char const *file_name, char const *func_name, int line) {
    SOURCE_LOCATION loc = {file_name, func_name, line};
    return loc;
}
#define source_location() source_location__(__FILE__, __func__, __LINE__)

/* string *********************************************************************/

size_t kstrlen(char const *s);
int kstrcmp(char const *s1, char const *s2);
int kstrncmp(char const *s1, char const *s2, size_t n);
char *kstrchr(char const *s, int c);
char *kstrrchr(char const *s, int c);
void kmemset(void *s, int c, size_t n);
void kmemcpy(void *restrict dest, const void *restrict src, size_t n);
char *kstrdup(char const *s);
void kmemcpy32(void *restrict s1, const void *restrict s2, size_t n);
int kmemcmp(char const *s1, char const *s2, size_t n);

#endif
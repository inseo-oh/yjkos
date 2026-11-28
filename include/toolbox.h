/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef YJKERNEL_TOOLBOX_H__
#define YJKERNEL_TOOLBOX_H__
#include <printf-4.2.1/printf.h>
#include <stdbool.h>
#include <stddef.h>

#undef printf
#define tb_printf printf_

/* assert *********************************************************************/

void tb_assert_fail__(char const *expr, char const *file, int line);
#define tb_assert(expr) \
    ((expr) ? (void)0 : tb_assert_fail__(#expr, __FILE__, __LINE__))

/* misc math ******************************************************************/

#define tb_is_aligned_(_value, _align) (((_value) & ((_align) - 1)) == 0)
#define tb_align_down_(_value, _align) ((_value) - ((_value) & ((_align) - 1)))
#define tb_align_up_(_value, _align) tb_align_down_((_value) + ((_align) - 1), (_align))
#define tb_size_to_blocks_(_size, _block_size) (tb_align_up_((_size), (_block_size))) / (_block_size)

static inline long tb_is_aligned(size_t value, size_t align) {
    return tb_is_aligned_(value, align);
}
static inline long tb_align_down(size_t value, size_t align) {
    return tb_align_down_(value, align);
}
static inline long tb_align_up(size_t value, size_t align) {
    return tb_align_up_(value, align);
}
static inline long tb_size_to_blocks(size_t size, size_t block_size) {
    return tb_size_to_blocks_(size, block_size);
}

/* bitmap *********************************************************************/

typedef size_t TB_BITMAP_WORD;
#define BITS_PER_WORD (sizeof(TB_BITMAP_WORD) * 8)

#define tb_bitmap_needed_word_count_(_bits) tb_size_to_blocks_((_bits), BITS_PER_WORD)
static inline long tb_bitmap_needed_word_count(long bits) {
    return tb_bitmap_needed_word_count_(bits);
}

typedef struct {
    TB_BITMAP_WORD *words;
    long words_len;
} TB_BITMAP;

#define BITMAP_NOT_FOUND -1
long tb_bitmap_find_first_set_bit(TB_BITMAP const *self, long start_pos);
long tb_bitmap_find_last_contiguous_bit(TB_BITMAP const *self, long start_pos);
long tb_bitmap_find_set_bits(TB_BITMAP const *self, long start_pos, long min_len);
bool tb_bitmap_are_bits_set(TB_BITMAP const *self, long offset, long len);
void tb_bitmap_set_bits(TB_BITMAP *self, long offset, long len);
void tb_bitmap_clear_bits(TB_BITMAP *self, long offset, long len);
void tb_bitmap_set_bit(TB_BITMAP *self, long offset);
void tb_bitmap_clear_bit(TB_BITMAP *self, long offset);
bool tb_bitmap_is_bit_set(TB_BITMAP const *self, long offset);

/* human_size *****************************************************************/
void tb_to_human_readable_len(long *len_out, char const **unit_out, long in_len);

/* list ***********************************************************************/

typedef struct tb_list_node_header {
    void *prev;
    void *next;
} TB_LIST_NODE_HEADER;

typedef struct {
    void *front;
    void *back;
} TB_LIST;
void tb_list_insert_front(TB_LIST *self, TB_LIST_NODE_HEADER *node);
void tb_list_insert_back(TB_LIST *self, TB_LIST_NODE_HEADER *node);
void tb_list_insert_after(TB_LIST *self, TB_LIST_NODE_HEADER *after, TB_LIST_NODE_HEADER *node);
void tb_list_insert_before(TB_LIST *self, TB_LIST_NODE_HEADER *before, TB_LIST_NODE_HEADER *node);
void tb_list_remove(TB_LIST *self, TB_LIST_NODE_HEADER *node);

/* heap ***********************************************************************/

typedef struct {
    long page_size;
    long block_size;
    long free_block_count;
    TB_LIST heap_pool_list; /* POOL_HEADER items (see lib_heap.c) */
    TB_LIST alloc_list;     /* ALLOC_HEADER items (see lib_heap.c) */
} TB_HEAP;

void tb_heap_add_mem(TB_HEAP *self, void *mem, long mem_size);
void *tb_heap_alloc(TB_HEAP *self, long size);
void tb_heap_free(TB_HEAP *self, void *ptr);
void *tb_heap_realloc(TB_HEAP *self, void *ptr, long new_size);

/* source_location ************************************************************/

typedef struct {
    char const *file_name;
    char const *func_name;
    int line;
} TB_SOURCE_LOCATION;

static inline TB_SOURCE_LOCATION tb_source_location__(char const *file_name, char const *func_name, int line) {
    TB_SOURCE_LOCATION loc = {file_name, func_name, line};
    return loc;
}
#define tb_source_location() tb_source_location__(__FILE__, __func__, __LINE__)

/* string *********************************************************************/

size_t tb_strlen(char const *s);
int tb_strcmp(char const *s1, char const *s2);
int tb_strncmp(char const *s1, char const *s2, size_t n);
char *tb_strchr(char const *s, int c);
char *tb_strrchr(char const *s, int c);
void tb_memset(void *s, int c, size_t n);
void tb_memcpy(void *restrict dest, const void *restrict src, size_t n);
char *tb_strdup(char const *s);
void tb_memcpy32(void *restrict s1, const void *restrict s2, size_t n);
int tb_memcmp(char const *s1, char const *s2, size_t n);

#endif
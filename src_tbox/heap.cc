/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <stdalign.h>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.hh>
#include <toolbox/base.hh>
#include <toolbox/bitmap.hh>
#include <toolbox/heap.hh>
#include <toolbox/list.hh>
#include <toolbox/memory.hh>
#include <toolbox/util.hh>

static uint8_t const POISON_VALUES[] = {
    0xe9, 0x29, 0xf3, 0xfb,
    0xd7, 0x67, 0xaa, 0x5a};

struct POOL_HEADER {
    tb::LIST_NODE_HEADER list_node_header;
    tb::MAX_ALIGN *block_pool;
    tb::BITMAP block_bitmap;
    long block_count;
    long used_block_count;
    long page_count;
    __extension__ tb::MAX_ALIGN data[0];
};

struct ALLOC_HEADER {
    tb::LIST_NODE_HEADER list_node_header;
    POOL_HEADER *pool;
    long block_count;
    long size;
    __extension__ tb::MAX_ALIGN data[0];
};

struct heap {
    long page_size;
    long block_size;
    long free_block_count;
    tb::LIST heap_pool_list; /* POOL_HEADER items */
    tb::LIST alloc_list;     /* ALLOC_HEADER items */
};

static long actual_alloc_size(long size) {
    return size + sizeof(ALLOC_HEADER) + sizeof(POISON_VALUES);
}
static ALLOC_HEADER *alloc_header_of(void *ptr) {
    if ((ptr == NULL) || (!tb::util::is_aligned((uintptr_t)ptr, TB_ALIGNOF(tb::MAX_ALIGN))) || ((uintptr_t)ptr < offsetof(ALLOC_HEADER, data))) {
        return NULL;
    }
    return (ALLOC_HEADER *)(void *)((char *)ptr - offsetof(ALLOC_HEADER, data));
}

static void check_heap_overflow(tb::HEAP *self) {
    bool die = false;
    for (ALLOC_HEADER *alloc = static_cast<ALLOC_HEADER *>(self->alloc_list.front); alloc != NULL; alloc = static_cast<ALLOC_HEADER *>(alloc->list_node_header.next)) {
        bool corrupted = false;
        uint8_t *poision = &((uint8_t *)alloc->data)[alloc->size];
        for (size_t i = 0; i < sizeof(POISON_VALUES); i++) {
            if (poision[i] != POISON_VALUES[i]) {
                tb_printf("Heap: Bad poision value at offset %lu: expected %02x, got %02x\n", (long)i, POISON_VALUES[i], poision[i]);
                corrupted = true;
            }
        }
        if (corrupted) {
            tb_printf("Heap: Allocation at %p is corrupted\n", (void *)alloc);
            die = true;
        }
    }
    if (die) {
        tb_printf("Heap overflow detected");
        while (1) {
        }
    }
}
static long byte_count_for_block_count(tb::HEAP *self, long block_count) {
    return (self->block_size * block_count) - (sizeof(ALLOC_HEADER) + sizeof(POISON_VALUES));
}
static void *alloc_from_pool(tb::HEAP *self, POOL_HEADER *pool, long size) {
    uintptr_t alloc_off = 0;
    if (size == 0) {
        return NULL;
    }
    ALLOC_HEADER *alloc = NULL;
    if ((SIZE_MAX - sizeof(ALLOC_HEADER)) < (size_t)size) {
        return NULL;
    }
    long actual_size = actual_alloc_size(size);
    long block_count = tb::util::size_to_blocks(actual_size, self->block_size);
    long block_index = tb::bitmap::find_set_bits(&pool->block_bitmap, 0, block_count);
    if (block_index < 0) {
        goto out;
    }
    for (long i = 0; i < block_count; i++) {
        tb_assert(tb::bitmap::is_bit_set(&pool->block_bitmap, block_index + i));
    }
    tb::bitmap::clear_bits(&pool->block_bitmap, block_index, block_count);
    for (long i = 0; i < block_count; i++) {
        tb_assert(!tb::bitmap::is_bit_set(&pool->block_bitmap, block_index + i));
    }
    alloc_off = block_index * self->block_size;
    tb_assert(tb::util::is_aligned(alloc_off, TB_ALIGNOF(tb::MAX_ALIGN)));
    alloc = (ALLOC_HEADER *)((char *)pool->block_pool + alloc_off);
    pool->used_block_count += block_count;
out:
    if (alloc == NULL) {
        return NULL;
    }
    alloc->pool = pool;
    alloc->block_count = block_count;
    alloc->size = size;
    tb_assert(block_count <= self->free_block_count);
    self->free_block_count -= block_count;
    tb::memory::set(alloc->data, 0x90, size);
    /* Setup poision values ***************************************************/
    uint8_t *poison_dest = &((uint8_t *)alloc->data)[size];
    for (size_t i = 0; i < sizeof(POISON_VALUES); i++) {
        poison_dest[i] = POISON_VALUES[i];
    }
    tb::list::insert_back(&self->alloc_list, &alloc->list_node_header);
    return alloc->data;
}
void tb::heap::add_mem(tb::HEAP *self, void *mem, long mem_size) {
    long max_block_count = tb::util::size_to_blocks(mem_size, self->block_size);

    long words_len = tb::bitmap::needed_word_count(max_block_count);
    long metadata_size = sizeof(POOL_HEADER) + (words_len * sizeof(uint32_t));
    long max_size = metadata_size + (max_block_count * self->block_size);
    long page_count = tb::util::size_to_blocks(max_size, self->page_size);
    POOL_HEADER *pool = static_cast<POOL_HEADER *>(mem);
    long bitmap_size = 0;
    long pool_block_count = 0;

    /* We have to make sure that total size doesn't exceed size of that buffer. */
    while (mem_size < (page_count * self->page_size)) {
        page_count--;
    }

    /* Now we calculate the actual size ***************************************/
    long total_block_count = tb::util::size_to_blocks(page_count * self->page_size, self->block_size);

    words_len = tb::bitmap::needed_word_count(total_block_count);
    bitmap_size = words_len * sizeof(uint32_t);
    /* Align the absolute address, since the supplied buffer may be unaligned. */
    uintptr_t pool_data_addr = (uintptr_t)pool->data;
    uintptr_t pool_start_addr = pool_data_addr + bitmap_size;
    uintptr_t pool_alignment = TB_ALIGNOF(tb::MAX_ALIGN);
    pool_start_addr = (pool_start_addr + pool_alignment - 1) & ~(pool_alignment - 1);
    bitmap_size = pool_start_addr - pool_data_addr;

    long total_size = total_block_count * self->block_size;
    long max_pool_size = total_size - bitmap_size - sizeof(POOL_HEADER);
    pool_block_count = max_pool_size / self->block_size;

    /* Initialize the pool.****************************************************/
    char *pool_start = (char *)pool_start_addr;
    tb_assert(((uintptr_t)pool_start % TB_ALIGNOF(tb::MAX_ALIGN)) == 0);
    pool->page_count = page_count;
    pool->block_bitmap.words_len = words_len;
    pool->block_bitmap.words = (uint32_t *)pool->data;
    pool->block_pool = (tb::MAX_ALIGN *)pool_start;
    pool->block_count = pool_block_count;
    pool->used_block_count = 0;
    tb::memory::set(pool->block_bitmap.words, 0, pool->block_bitmap.words_len * sizeof(*pool->block_bitmap.words));
    tb::bitmap::set_bits(&pool->block_bitmap, 0, pool_block_count);

    self->free_block_count += pool->block_count;
    tb::list::insert_back(&self->heap_pool_list, &pool->list_node_header);
}
void *tb::heap::alloc(tb::HEAP *self, long size) {
    check_heap_overflow(self);
    long actual_size = actual_alloc_size(size);
    long actual_block_count = tb::util::size_to_blocks(actual_size, self->block_size);

    if (size == 0) {
        return NULL;
    }
    if ((SIZE_MAX - sizeof(ALLOC_HEADER)) < (size_t)size) {
        return NULL;
    }
    void *result = NULL;
    if (actual_block_count < self->free_block_count) {
        for (POOL_HEADER *pool = static_cast<POOL_HEADER *>(self->heap_pool_list.front); pool != NULL; pool = static_cast<POOL_HEADER *>(pool->list_node_header.next)) {
            result = alloc_from_pool(self, pool, size);
            if (result != NULL) {
                break;
            }
        }
    }
    if (result != NULL) {
        tb::memory::set(result, 0, size);
    }
    check_heap_overflow(self);
    return result;
}
void tb::heap::free(tb::HEAP *self, void *ptr) {
    if (ptr == NULL) {
        return;
    }
    check_heap_overflow(self);
    ALLOC_HEADER *alloc = alloc_header_of(ptr);
    tb::list::remove(&self->alloc_list, &alloc->list_node_header);
    tb_assert(alloc != NULL);
    tb_assert(alloc->pool);
    uintptr_t pool_start_addr = (uintptr_t)alloc->pool->block_pool;
    uintptr_t pool_end_addr = pool_start_addr + (alloc->pool->block_count * self->block_size);
    uintptr_t alloc_start_addr = (uintptr_t)ptr;
    uintptr_t alloc_end_addr = (uintptr_t)alloc + alloc->block_count * self->block_size;
    tb_assert(pool_start_addr <= alloc_start_addr);
    tb_assert(alloc_start_addr < pool_end_addr);
    tb_assert(pool_start_addr <= alloc_end_addr);
    tb_assert(alloc_end_addr <= pool_end_addr);
    tb_assert(alloc->block_count <= alloc->pool->used_block_count);
    uintptr_t offset_in_pool = (uintptr_t)alloc - pool_start_addr;
    long block_index = offset_in_pool / self->block_size;
    tb::bitmap::set_bits(&alloc->pool->block_bitmap, (long)block_index, alloc->block_count);
    alloc->pool->used_block_count -= alloc->block_count;
    self->free_block_count += alloc->block_count;
    tb::memory::set(alloc, 0x6f, alloc->block_count * self->block_size);
    check_heap_overflow(self);
    return;
}
void *tb::heap::realloc(tb::HEAP *self, void *ptr, long new_size) {
    if (ptr == NULL) {
        return tb::heap::alloc(self, new_size);
    }
    check_heap_overflow(self);
    ALLOC_HEADER *alloc = alloc_header_of(ptr);
    tb_assert(alloc != NULL);
    long copy_size = 0;
    if (new_size < alloc->size) {
        copy_size = new_size;
    } else {
        copy_size = alloc->size;
    }
    void *new_mem = tb::heap::alloc(self, new_size);
    if (new_mem == NULL) {
        goto out;
    }
    tb::memory::copy(new_mem, ptr, copy_size);
    tb::heap::free(self, ptr);
out:
    check_heap_overflow(self);
    return new_mem;
}

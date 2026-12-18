// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include <stdalign.h>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.h>
#include <toolbox/base.h>
#include <toolbox/bitmap.h>
#include <toolbox/heap.h>
#include <string.h>
#include <toolbox/util.h>

static uint8_t const POISON_VALUES[] = {
    0xe9, 0x29, 0xf3, 0xfb,
    0xd7, 0x67, 0xaa, 0x5a};

typedef struct POOL_HEADER {
    LIST_NODE_HEADER list_node_header;
    MAX_ALIGN *block_pool;
    BITMAP block_bitmap;
    long block_count;
    long used_block_count;
    long page_count;
    uint8_t data[] __attribute__((aligned(ALIGNOF(MAX_ALIGN))));
} POOL_HEADER;

typedef struct ALLOC_HEADER {
    LIST_NODE_HEADER list_node_header;
    POOL_HEADER *pool;
    long block_count;
    long requested_size_bytes;
    uint8_t data[] __attribute__((aligned(ALIGNOF(MAX_ALIGN))));
} ALLOC_HEADER;



static long actual_alloc_size(long size) {
    return size + sizeof(ALLOC_HEADER) + sizeof(POISON_VALUES);
}
static ALLOC_HEADER *alloc_header_of(void *ptr) {
    if ((ptr == NULL) || (!is_aligned((uintptr_t)ptr, ALIGNOF(MAX_ALIGN))) || ((uintptr_t)ptr < offsetof(ALLOC_HEADER, data))) {
        return NULL;
    }
    return (ALLOC_HEADER *)(void *)((char *)ptr - offsetof(ALLOC_HEADER, data));
}

static void check_heap_overflow(HEAP *self) {
    bool die = false;
    for (ALLOC_HEADER *alloc = (ALLOC_HEADER *)self->alloc_list.front; alloc != NULL; alloc = (ALLOC_HEADER *)(alloc->list_node_header.next)) {
        bool corrupted = false;
        uint8_t *poison = &((uint8_t *)alloc->data)[alloc->requested_size_bytes];
        for (size_t i = 0; i < sizeof(POISON_VALUES); i++) {
            if (poison[i] != POISON_VALUES[i]) {
                printf("Heap: Bad poison value at offset %lu: expected %02x, got %02x\n", (long)i, POISON_VALUES[i], poison[i]);
                corrupted = true;
            }
        }
        if (corrupted) {
            printf("Heap: Allocation at %p is corrupted\n", (void *)alloc);
            die = true;
        }
    }
    if (die) {
        printf("Heap overflow detected");
        while (1) {
        }
    }
}
static long byte_count_for_block_count(HEAP *self, long block_count) {
    return (self->block_size * block_count) - (sizeof(ALLOC_HEADER) + sizeof(POISON_VALUES));
}
static void *alloc_from_pool(HEAP *self, POOL_HEADER *pool, long size) {
    uintptr_t alloc_off = 0;
    if (size == 0) {
        return NULL;
    }
    ALLOC_HEADER *alloc = NULL;
    if ((SIZE_MAX - sizeof(ALLOC_HEADER)) < (size_t)size) {
        return NULL;
    }
    long actual_size = actual_alloc_size(size);
    long block_count = size_to_blocks(actual_size, self->block_size);
    long block_idx = bitmap_find_first_contig_set_bits(&(pool->block_bitmap), 0, block_count);
    if (block_idx < 0) {
        goto out;
    }
    for (long i = 0; i < block_count; i++) {
        assert(bitmap_is_bit_set(&(pool->block_bitmap), block_idx + i));
    }
    bitmap_clear_bits(&(pool->block_bitmap), block_idx, block_count);
    for (long i = 0; i < block_count; i++) {
        assert(!bitmap_is_bit_set(&(pool->block_bitmap), block_idx + i));
    }
    alloc_off = block_idx * self->block_size;
    assert(is_aligned(alloc_off, ALIGNOF(MAX_ALIGN)));
    alloc = (ALLOC_HEADER *)((char *)pool->block_pool + alloc_off);
    pool->used_block_count += block_count;
out:
    if (alloc == NULL) {
        return NULL;
    }
    alloc->pool = pool;
    alloc->block_count = block_count;
    alloc->requested_size_bytes = size;
    assert(block_count <= self->free_block_count);
    self->free_block_count -= block_count;
    memset(alloc->data, 0x90, size);
    // Setup poison values ================================================*===
    uint8_t *poison_dest = &((uint8_t *)alloc->data)[size];
    for (size_t i = 0; i < sizeof(POISON_VALUES); i++) {
        poison_dest[i] = POISON_VALUES[i];
    }
    list_insert_back(&(self->alloc_list), &alloc->list_node_header);
    return alloc->data;
}
void heap_add_region(HEAP *self, void *region_base, long region_size_bytes) {
    long max_block_count = size_to_blocks(region_size_bytes, self->block_size);

    long words_len = bitmap_needed_word_count(max_block_count);
    long metadata_size = sizeof(POOL_HEADER) + (words_len * sizeof(uint32_t));
    long max_size = metadata_size + (max_block_count * self->block_size);
    long page_count = size_to_blocks(max_size, self->page_size);
    POOL_HEADER *pool = (POOL_HEADER *)region_base;
    long bitmap_size = 0;
    long pool_block_count = 0;

    // We have to make sure that total size doesn't exceed size of that buffer.
    while (region_size_bytes < (page_count * self->page_size)) {
        page_count--;
    }

    // Now we calculate the actual size ====================================*===
    long total_block_count = size_to_blocks(page_count * self->page_size, self->block_size);

    words_len = bitmap_needed_word_count(total_block_count);
    bitmap_size = words_len * sizeof(uint32_t);
    // Don't forget to align! ==================================================
    bitmap_size += (ALIGNOF(MAX_ALIGN) - (bitmap_size % ALIGNOF(MAX_ALIGN)));

    long total_size = total_block_count * self->block_size;
    long max_pool_size = total_size - bitmap_size - sizeof(POOL_HEADER);
    pool_block_count = max_pool_size / self->block_size;

    // Initialize the pool.=====================================================
    char *pool_start = ((char *)pool->data) + bitmap_size;
    assert(((uintptr_t)pool_start % ALIGNOF(MAX_ALIGN)) == 0);
    pool->page_count = page_count;
    pool->block_bitmap.words_len = words_len;
    pool->block_bitmap.words = (uint32_t *)pool->data;
    pool->block_pool = (MAX_ALIGN *)pool_start;
    pool->block_count = pool_block_count;
    pool->used_block_count = 0;
    memset(pool->block_bitmap.words, 0, pool->block_bitmap.words_len * sizeof(*pool->block_bitmap.words));
    bitmap_set_bits(&(pool->block_bitmap), 0, pool_block_count);

    self->free_block_count += pool->block_count;
    list_insert_back(&(self->heap_pool_list), &pool->list_node_header);
}
void *heap_alloc(HEAP *self, long size) {
    check_heap_overflow(self);
    long actual_size = actual_alloc_size(size);
    long actual_block_count = size_to_blocks(actual_size, self->block_size);

    if (size == 0) {
        return NULL;
    }
    if ((SIZE_MAX - sizeof(ALLOC_HEADER)) < (size_t)size) {
        return NULL;
    }
    void *result = NULL;
    if (actual_block_count < self->free_block_count) {
        for (POOL_HEADER *pool = (POOL_HEADER *)self->heap_pool_list.front; pool != NULL; pool = (POOL_HEADER *)(pool->list_node_header.next)) {
            result = alloc_from_pool(self, pool, size);
            if (result != NULL) {
                break;
            }
        }
    }
    if (result != NULL) {
        memset(result, 0, size);
    }
    check_heap_overflow(self);
    return result;
}
void heap_free_mem(HEAP *self, void *ptr) {
    if (ptr == NULL) {
        return;
    }
    check_heap_overflow(self);
    ALLOC_HEADER *alloc = alloc_header_of(ptr);
    assert(alloc != NULL);
    list_remove(&(self->alloc_list), &alloc->list_node_header);
    assert(alloc->pool);
    uintptr_t pool_start_addr = (uintptr_t)alloc->pool->block_pool;
    uintptr_t pool_end_addr = pool_start_addr + (alloc->pool->block_count * self->block_size);
    uintptr_t alloc_start_addr = (uintptr_t)ptr;
    uintptr_t alloc_end_addr = (uintptr_t)alloc + alloc->block_count * self->block_size;
    assert(pool_start_addr <= alloc_start_addr);
    assert(alloc_start_addr < pool_end_addr);
    assert(pool_start_addr <= alloc_end_addr);
    assert(alloc_end_addr <= pool_end_addr);
    assert(alloc->block_count <= alloc->pool->used_block_count);
    uintptr_t offset_in_pool = (uintptr_t)alloc - pool_start_addr;
    long block_idx = offset_in_pool / self->block_size;
    bitmap_set_bits(&(alloc->pool->block_bitmap), (long)block_idx, alloc->block_count);
    alloc->pool->used_block_count -= alloc->block_count;
    self->free_block_count += alloc->block_count;
    memset(alloc, 0x6f, alloc->block_count * self->block_size);
    check_heap_overflow(self);
    return;
}
void *heap_realloc(HEAP *self, void *ptr, long new_size) {
    if (ptr == NULL) {
        return heap_alloc(self, new_size);
    }
    check_heap_overflow(self);
    ALLOC_HEADER *alloc = alloc_header_of(ptr);
    assert(alloc != NULL);
    long copy_size = 0;
    if (new_size < alloc->requested_size_bytes) {
        copy_size = new_size;
    } else {
        copy_size = alloc->requested_size_bytes;
    }
    void *new_mem = heap_alloc(self, new_size);
    if (new_mem == NULL) {
        goto out;
    }
    memcpy(new_mem, ptr, copy_size);
    heap_free_mem(self, ptr);
out:
    check_heap_overflow(self);
    return new_mem;
}

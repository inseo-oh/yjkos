// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once
#include <toolbox/base.h>
#include <toolbox/list.h>

typedef union MAX_ALIGN {
    char dummy;
} MAX_ALIGN
#ifndef DOXYGEN
__attribute__((aligned(16)))
#endif
;

typedef struct HEAP {
    long page_size;
    long block_size;
    long free_block_count;
    LIST heap_pool_list;
    LIST alloc_list;
} HEAP;

void heap_add_region(HEAP *self, void *region_base, long region_size_bytes);
void *heap_alloc(HEAP *self, long size);
void heap_free_mem(HEAP *self, void *ptr);
void *heap_realloc(HEAP *self, void *ptr, long new_size);
void *heap_malloc(size_t size);
void heap_free(void *ptr);

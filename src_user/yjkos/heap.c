// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include <kernel/mem/vmm.h>
#include <kernel/result.h>
#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.h>
#include <toolbox/base.h>
#include <toolbox/heap.h>
#include <user/syscall.h>
#include <user/system.h>

static HEAP s_heap;
static bool s_initialized = false;

static void init(void) {
    assert(!s_initialized);
    s_heap.page_size = system_page_size();
    s_heap.block_size = 64;
    long heap_size = 1024 * 1024 * 4; // TODO: Get from kernel
    void *alloc;
    RESULT res = syscall_vmm_alloc(&alloc, heap_size, VMM_MAP_FLAG_WRITE);
    if (res != RESULT_OK) {
        printf("heap: unable to allocate initial heap (%08lx: %s)\n", (unsigned long)res, strerror(res));
    }
    assert(res == RESULT_OK);
    heap_add_region(&s_heap, alloc, heap_size);
    s_initialized = true;
}

void *heap_malloc(size_t size) {
    if (size > (size_t)LONG_MAX) {
        return NULL;
    }
    if (!s_initialized) {
        init();
    }
    if (size == 0) {
        size = 1;
    }
    return heap_alloc(&s_heap, (long)size);
}

void heap_free(void *ptr) {
    if (ptr != NULL) {
        heap_free_mem(&s_heap, ptr);
    }
}

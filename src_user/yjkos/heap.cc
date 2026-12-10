/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

#include <kernel/mem/vmm.hh>
#include <kernel/result.hh>
#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.hh>
#include <toolbox/base.hh>
#include <toolbox/heap.hh>
#include <user/syscall.hh>
#include <user/system.hh>

static tb::HEAP s_heap;
static bool s_initialized = false;

static void init(void) {
    tb_assert(!s_initialized);
    s_heap.page_size = u::system::page_size();
    s_heap.block_size = 64;
    long tb_heap_size = 1024 * 1024 * 4; /* TODO: Get from kernel */
    void *alloc;
    krnl::RESULT res = u::syscall::vmm_alloc(&alloc, tb_heap_size, krnl::VMM_MAP_FLAG_WRITE);
    if (res != krnl::RESULT_OK) {
        tb_printf("heap: unable to allocate initial heap (%08lx: %s)\n", (unsigned long)res, krnl::strerror(res));
    }
    tb_assert(res == krnl::RESULT_OK);
    tb::heap::add_mem(&s_heap, alloc, tb_heap_size);
    s_initialized = true;
}

void *tb::heap::malloc(size_t size) {
    if (size > (size_t)LONG_MAX) {
        return NULL;
    }
    if (!s_initialized) {
        init();
    }
    if (size == 0) {
        size = 1;
    }
    return tb::heap::alloc(&s_heap, (long)size);
}

void tb::heap::free_alloc(void *ptr) {
    if (ptr != NULL) {
        tb::heap::free(&s_heap, ptr);
    }
}

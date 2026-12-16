/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef YJKOS_TOOLBOX_HEAP_HH__
#define YJKOS_TOOLBOX_HEAP_HH__
#include <toolbox/base.hh>
#include <toolbox/list.hh>

namespace tb {

union MAX_ALIGN {
    char dummy;
}
#ifndef DOXYGEN
__attribute__((aligned(16)))
#endif
;

struct HEAP {
    long page_size;
    long block_size;
    long free_block_count;
    LIST heap_pool_list;
    LIST alloc_list;

    void add_region(void *region_base, long region_size_bytes);

    void *alloc(long size);

    void free(void *ptr);

    void *realloc(void *ptr, long new_size);
};

namespace heap {

void *malloc(size_t size);

void free(void *ptr);

} // namespace heap

} // namespace tb

#endif

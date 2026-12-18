// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once
#include <toolbox/base.h>
#include <toolbox/srcloc.h>

static inline long is_aligned(size_t value, size_t align) {
    return (value & (align - 1)) == 0;
}
static inline long align_down(size_t value, size_t align) {
    return value - (value & (align - 1));
}
static inline long align_up(size_t value, size_t align) {
    return align_down(value + (align - 1), align);
}
static inline long size_to_blocks(size_t size, size_t block_size) {
    return align_up(size, block_size) / block_size;
}

/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef YJKOS_TOOLBOX_UTIL_HH__
#define YJKOS_TOOLBOX_UTIL_HH__
#include <toolbox/base.hh>
#include <toolbox/srcloc.hh>

namespace tb {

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

static inline SRC_LOC src_loc(char const *file_name, char const *func_name, int line) {
    SRC_LOC loc = {file_name, func_name, line};
    return loc;
}

} // namespace tb

#define tb_src_loc() tb::src_loc(__FILE__, __func__, __LINE__)

#endif

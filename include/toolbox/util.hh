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

namespace util {

/**
 * Tests whether `value` is aligned to `align`.
 * @param value Value to test.
 * @param align Alignment, which must be a power of two.
 * @return Nonzero if `value` is aligned; otherwise, zero.
 */
static inline long is_aligned(size_t value, size_t align) {
    return (value & (align - 1)) == 0;
}
/**
 * Rounds `value` down to the nearest multiple of `align`.
 * @param value Value to round down.
 * @param align Alignment, which must be a power of two.
 * @return Rounded-down value.
 */
static inline long align_down(size_t value, size_t align) {
    return value - (value & (align - 1));
}
/**
 * Rounds `value` up to the nearest multiple of `align`.
 * @param value Value to round up.
 * @param align Alignment, which must be a power of two.
 * @return Rounded-up value.
 */
static inline long align_up(size_t value, size_t align) {
    return align_down(value + (align - 1), align);
}
/**
 * Returns the number of blocks needed to hold `size` bytes.
 * @param size Number of bytes.
 * @param block_size Size of each block in bytes. It must be a power of two.
 * @return Number of blocks, rounded up to the next whole block.
 */
static inline long size_to_blocks(size_t size, size_t block_size) {
    return align_up(size, block_size) / block_size;
}

/** Creates a source location from the specified file, function, and line. */
static inline SOURCE_LOCATION source_location(char const *file_name, char const *func_name, int line) {
    SOURCE_LOCATION loc = {file_name, func_name, line};
    return loc;
}

} // namespace util

} // namespace tb

/** Creates a SOURCE_LOCATION for the current call site. */
#define tb_source_location() tb::util::source_location(__FILE__, __func__, __LINE__)

#endif

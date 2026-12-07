/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef INCLUDE_KERNEL_UTIL_HH__
#define INCLUDE_KERNEL_UTIL_HH__
#include <stddef.h>

namespace krnl {

/** Checks whether adding two nonnegative values exceeds a maximum. */
static inline bool add_will_overflow(size_t x, size_t y, size_t max_value) {
    return max_value - y < x;
}

/** Checks whether multiplying nonnegative values exceeds a maximum. */
static inline bool mul_will_overflow(size_t x, size_t y, size_t max_value) {
    return max_value / y < x;
}

} // namespace krnl

#endif

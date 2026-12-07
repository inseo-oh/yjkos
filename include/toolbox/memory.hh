/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef YJKOS_TOOLBOX_MEMORY_HH__
#define YJKOS_TOOLBOX_MEMORY_HH__
#include <toolbox/base.hh>

namespace tb {

namespace memory {

/**
 * Sets the first `n` bytes of `s` to `c` converted to `char`.
 * @param s Memory to set.
 * @param c Value to write to each byte.
 * @param n Number of bytes to set.
 */
void set(void *s, int c, size_t n);

/**
 * Copies `n` bytes from `src` to `dest`. The memory ranges must not overlap.
 * @param dest Destination buffer.
 * @param src Source buffer.
 * @param n Number of bytes to copy.
 */
void copy(void *TB_RESTRICT dest, const void *TB_RESTRICT src, size_t n);

/**
 * Copies `n` 32-bit words from `s2` to `s1`. The memory ranges must not overlap.
 * @param s1 Destination buffer.
 * @param s2 Source buffer.
 * @param n Number of 32-bit words to copy.
 */
void copy32(void *TB_RESTRICT s1, const void *TB_RESTRICT s2, size_t n);

/**
 * Compares the first `n` bytes of `s1` and `s2`.
 * @param s1 First memory region.
 * @param s2 Second memory region.
 * @param n Number of bytes to compare.
 * @return Zero if the regions match; otherwise, the difference at the first mismatch.
 */
int compare(char const *s1, char const *s2, size_t n);

} // namespace memory

} // namespace tb

#endif

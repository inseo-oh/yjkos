/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef YJKOS_TOOLBOX_C_API_H__
#define YJKOS_TOOLBOX_C_API_H__
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif
/**
 * C-compatible byte copy; the source and destination ranges must not overlap.
 * @param dest Destination byte range.
 * @param src Source byte range.
 * @param n Number of bytes to copy.
 */
void tb_memcpy(void *dest, const void *src, size_t n);
/**
 * C-compatible byte fill; writes `n` copies of `c` converted to `char`.
 * @param s Byte range to fill.
 * @param c Value to write.
 * @param n Number of bytes to fill.
 */
void tb_memset(void *s, int c, size_t n);
/**
 * C-compatible byte comparison.
 * @param s1 First byte range.
 * @param s2 Second byte range.
 * @param n Number of bytes to compare.
 * @return Zero when the ranges match; otherwise, the first byte difference.
 */
int tb_memcmp(char const *s1, char const *s2, size_t n);
/**
 * C-compatible string length, excluding the terminating null byte.
 * @param s Null-terminated string.
 * @return Number of characters before the terminating null byte.
 */
size_t tb_strlen(char const *s);
/**
 * C-compatible null-terminated string comparison.
 * @param s1 First string.
 * @param s2 Second string.
 * @return Zero when equal; otherwise, the first character difference.
 */
int tb_strcmp(char const *s1, char const *s2);
/**
 * C-compatible comparison of up to `n` characters of two strings.
 * @param s1 First string.
 * @param s2 Second string.
 * @param n Maximum number of characters to compare.
 * @return Zero when the compared portions match; otherwise, the first difference.
 */
int tb_strncmp(char const *s1, char const *s2, size_t n);
#ifdef __cplusplus
}
#endif

#endif

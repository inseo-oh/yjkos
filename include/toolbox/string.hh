/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef YJKOS_TOOLBOX_STRING_HH__
#define YJKOS_TOOLBOX_STRING_HH__
#include <toolbox/base.hh>

namespace tb {

namespace string {

/**
 * Returns the length of a null-terminated string, excluding its terminator.
 * @param s String to measure.
 * @return Number of characters before the terminating null byte.
 */
size_t strlen(char const *s);

/**
 * Compares two null-terminated strings.
 * @param s1 First string.
 * @param s2 Second string.
 * @return Zero if the strings are equal; otherwise, the difference between the first mismatched characters.
 */
int strcmp(char const *s1, char const *s2);

/**
 * Compares up to `n` characters of two null-terminated strings.
 * @param s1 First string.
 * @param s2 Second string.
 * @param n Maximum number of characters to compare.
 * @return Zero if the compared characters are equal; otherwise, their difference at the first mismatch.
 */
int strncmp(char const *s1, char const *s2, size_t n);

/**
 * Finds the first occurrence of `c` in `s`, including the terminator when `c` is `\0`.
 * @param s Null-terminated string to search.
 * @param c Character to find.
 * @return Pointer to the matching character, or NULL if it is not found.
 */
char *strchr(char const *s, int c);

/**
 * Finds the last occurrence of `c` in `s`, including the terminator when `c` is `\0`.
 * @param s Null-terminated string to search.
 * @param c Character to find.
 * @return Pointer to the matching character, or NULL if it is not found.
 */
char *strrchr(char const *s, int c);

/**
 * Allocates and returns a copy of a null-terminated string.
 * @param s String to copy. It must be null-terminated.
 * @return Pointer to the copy, or NULL if allocation fails. Release it with `delete[]`.
 */
char *strdup(char const *s);

} // namespace string

} // namespace tb

#endif

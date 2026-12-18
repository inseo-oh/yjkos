// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include <stddef.h>
#include <string.h>

// https://pubs.opengroup.org/onlinepubs/9799919799/functions/memset.html
void *memset(void *dest, int byte_value, size_t n) {
    unsigned char *next = (unsigned char *)dest;
    for (size_t i = 0; i < n; i++) {
        *(next++) = (char)byte_value;
    }
    return dest;
}
// https://pubs.opengroup.org/onlinepubs/9799919799/functions/memcpy.html
void *memcpy(void *restrict dest, const void *restrict src, size_t n) {
#ifdef YJKERNEL_ARCH_I386
    int dummy[3];
    __asm__ volatile(
        "pushf\n"
        "cld\n"
        "rep movsb\n"
        "popf\n"
        : "=c"(dummy[0]),
          "=S"(dummy[1]),
          "=D"(dummy[2])
        : "c"(n),
          "S"(src),
          "D"(dest));
#else
    for (size_t i = 0; i < n; i++) {
        ((char *)dest)[i] = ((char const *)src)[i];
    }
#endif
    return dest;
}
void memcpy_u32_words(void *restrict dest, const void *restrict src, size_t word_count) {
#ifdef YJKERNEL_ARCH_I386
    int dummy[3];
    __asm__ volatile(
        "pushf\n"
        "cld\n"
        "rep movsl\n"
        "popf\n"
        : "=c"(dummy[0]),
          "=S"(dummy[1]),
          "=D"(dummy[2])
        : "c"(word_count),
          "S"(src),
          "D"(dest));
#else
#error TODO
#endif
}

int memcmp(void const *first, void const *second, size_t byte_count) {
    unsigned char const *first_bytes = first;
    unsigned char const *second_bytes = second;
    for (size_t idx = 0; idx < byte_count; idx++) {
        if (first_bytes[idx] != second_bytes[idx]) {
            return first_bytes[idx] - second_bytes[idx];
        }
    }
    return 0;
}

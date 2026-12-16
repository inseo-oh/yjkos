/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <stddef.h>
#include <toolbox/base.hh>
#include <toolbox/memory.hh>

/* https://pubs.opengroup.org/onlinepubs/9799919799/functions/memset.html */
void tb::memory::set(void *dest, int byte_value, size_t n) {
    char *next = (char *)dest;
    for (size_t i = 0; i < n; i++) {
        *(next++) = (char)byte_value;
    }
}
/* https://pubs.opengroup.org/onlinepubs/9799919799/functions/memcpy.html */
void tb::memory::copy(void *TB_RESTRICT dest, const void *TB_RESTRICT src, size_t n) {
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
}
void tb::memory::copy_u32_words(void *TB_RESTRICT dest, const void *TB_RESTRICT src, size_t word_count) {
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

int tb::memory::compare(char const *first, char const *second, size_t byte_count) {
    for (size_t idx = 0; idx < byte_count; idx++) {
        if (first[idx] != second[idx]) {
            return first[idx] - second[idx];
        }
    }
    return 0;
}

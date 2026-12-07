/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <stddef.h>
#include <toolbox/base.hh>
#include <toolbox/memory.hh>

/* https://pubs.opengroup.org/onlinepubs/9799919799/functions/memset.html */
void tb::memory::set(void *s, int c, size_t n) {
    char *next = (char *)s;
    for (size_t i = 0; i < n; i++) {
        *(next++) = (char)c;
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
        ((char *)s1)[i] = ((char const *)s2)[i];
    }
#endif
}
void tb::memory::copy32(void *TB_RESTRICT s1, const void *TB_RESTRICT s2, size_t n) {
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
        : "c"(n),
          "S"(s2),
          "D"(s1));
#else
#error TODO
#endif
}

int tb::memory::compare(char const *s1, char const *s2, size_t n) {
    for (size_t idx = 0; idx < n; idx++) {
        if (s1[idx] != s2[idx]) {
            return s1[idx] - s2[idx];
        }
    }
    return 0;
}

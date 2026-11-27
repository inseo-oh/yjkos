/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <kernel/kernel.h>
#include <kernel/lib.h>
#include <stddef.h>

/* https://pubs.opengroup.org/onlinepubs/9799919799/functions/strlen.html */
size_t kstrlen(char const *s) {
    size_t len = 0;
    for (char const *next = s; *next != '\0'; next++, len++) {
    }
    return len;
}
/* https://pubs.opengroup.org/onlinepubs/9799919799/functions/strcmp.html */
int kstrcmp(char const *s1, char const *s2) {
    for (size_t idx = 0;; idx++) {
        if (s1[idx] != s2[idx]) {
            return s1[idx] - s2[idx];
        }
        if (s1[idx] == 0) {
            break;
        }
    }
    return 0;
}
/* https://pubs.opengroup.org/onlinepubs/9799919799/functions/strncmp.html */
int kstrncmp(char const *s1, char const *s2, size_t n) {
    for (size_t idx = 0; idx < n; idx++) {
        if (s1[idx] != s2[idx]) {
            return s1[idx] - s2[idx];
        }
        if (s1[idx] == 0) {
            break;
        }
    }
    return 0;
}
/* https://pubs.opengroup.org/onlinepubs/9799919799/functions/strchr.html */
char *kstrchr(char const *s, int c) {
    for (char *next = (char *)s;; next++) {
        if (*next == c) {
            return next;
        }
        if (*next == '\0') {
            return NULL;
        }
    }
    return NULL;
}
/* https://pubs.opengroup.org/onlinepubs/9799919799/functions/strrchr.html */
char *kstrrchr(char const *s, int c) {
    char *result = NULL;
    for (char *next = (char *)s;; next++) {
        if (*next == c) {
            result = next;
        }
        if (*next == '\0') {
            break;
        }
    }
    return result;
}
/* https://pubs.opengroup.org/onlinepubs/9799919799/functions/memset.html */
void kmemset(void *s, int c, size_t n) {
    char *next = (char *)s;
    for (size_t i = 0; i < n; i++) {
        *(next++) = (char)c;
    }
}
/* https://pubs.opengroup.org/onlinepubs/9799919799/functions/memcpy.html */
void kmemcpy(void *restrict dest, const void *restrict src, size_t n) {
#ifdef YJKERNEL_ARCH_I586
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
/* https://pubs.opengroup.org/onlinepubs/9799919799/functions/strdup.html */
char *kstrdup(char const *s) {
    char *mem;
    size_t size = kstrlen(s) + 1;
    if (size == 0) {
        goto oom;
    }
    mem = (char *)kmalloc(size);
    if (mem == NULL) {
        goto oom;
    }
    kmemcpy(mem, s, size - 1);
    mem[size - 1] = '\0';
    return mem;
oom:
#ifndef YJKERNEL_SOURCE
    /*
     * We don't have global errno in kernel, so errno setup can only be done in userspace libc.
     */
    assert(!"TODO: Set errno value");
#endif
    return NULL;
}
void kmemcpy32(void *restrict s1, const void *restrict s2, size_t n) {
#ifdef YJKERNEL_ARCH_I586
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

int kmemcmp(char const *s1, char const *s2, size_t n) {
    for (size_t idx = 0; idx < n; idx++) {
        if (s1[idx] != s2[idx]) {
            return s1[idx] - s2[idx];
        }
    }
    return 0;
}
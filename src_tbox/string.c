// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include <stddef.h>
#include <string.h>

// https://pubs.opengroup.org/onlinepubs/9799919799/functions/strlen.html
size_t strlen(char const *s) {
    size_t len = 0;
    for (char const *next = s; *next != '\0'; next++, len++) {
    }
    return len;
}
// https://pubs.opengroup.org/onlinepubs/9799919799/functions/strcmp.html
int strcmp(char const *s1, char const *s2) {
    for (size_t idx = 0;; idx++) {
        unsigned char c1 = (unsigned char)s1[idx];
        unsigned char c2 = (unsigned char)s2[idx];
        if (c1 != c2) {
            return c1 - c2;
        }
        if (s1[idx] == 0) {
            break;
        }
    }
    return 0;
}
// https://pubs.opengroup.org/onlinepubs/9799919799/functions/strncmp.html
int strncmp(char const *s1, char const *s2, size_t n) {
    for (size_t idx = 0; idx < n; idx++) {
        unsigned char c1 = (unsigned char)s1[idx];
        unsigned char c2 = (unsigned char)s2[idx];
        if (c1 != c2) {
            return c1 - c2;
        }
        if (s1[idx] == 0) {
            break;
        }
    }
    return 0;
}
// https://pubs.opengroup.org/onlinepubs/9799919799/functions/strchr.html
char *strchr(char const *s, int c) {
    unsigned char target = (unsigned char)c;
    for (char *next = (char *)s;; next++) {
        if ((unsigned char)*next == target) {
            return next;
        }
        if (*next == '\0') {
            return NULL;
        }
    }
    return NULL;
}
// https://pubs.opengroup.org/onlinepubs/9799919799/functions/strrchr.html
char *strrchr(char const *s, int c) {
    unsigned char target = (unsigned char)c;
    char *result = NULL;
    for (char *next = (char *)s;; next++) {
        if ((unsigned char)*next == target) {
            result = next;
        }
        if (*next == '\0') {
            break;
        }
    }
    return result;
}

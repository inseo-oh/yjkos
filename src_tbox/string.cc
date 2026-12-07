/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <stddef.h>
#include <toolbox/string.hh>

/* https://pubs.opengroup.org/onlinepubs/9799919799/functions/strlen.html */
size_t tb::string::strlen(char const *s) {
    size_t len = 0;
    for (char const *next = s; *next != '\0'; next++, len++) {
    }
    return len;
}
/* https://pubs.opengroup.org/onlinepubs/9799919799/functions/strcmp.html */
int tb::string::strcmp(char const *s1, char const *s2) {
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
int tb::string::strncmp(char const *s1, char const *s2, size_t n) {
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
char *tb::string::strchr(char const *s, int c) {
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
char *tb::string::strrchr(char const *s, int c) {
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

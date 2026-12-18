/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#pragma once

#include <stddef.h>

void *memcpy(void *restrict dest, void const *restrict src, size_t n);
void *memset(void *dest, int byte_value, size_t n);
int memcmp(void const *first, void const *second, size_t byte_count);
size_t strlen(char const *s);
int strcmp(char const *s1, char const *s2);
int strncmp(char const *s1, char const *s2, size_t n);
char *strchr(char const *s, int c);
char *strrchr(char const *s, int c);
char *strdup(char const *s);
void memcpy_u32_words(void *restrict dest, void const *restrict src, size_t word_count);

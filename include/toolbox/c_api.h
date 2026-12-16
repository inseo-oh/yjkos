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
void tb_memcpy(void *dest, const void *src, size_t n);
void tb_memset(void *s, int c, size_t n);
int tb_memcmp(char const *s1, char const *s2, size_t n);
size_t tb_strlen(char const *s);
int tb_strcmp(char const *s1, char const *s2);
int tb_strncmp(char const *s1, char const *s2, size_t n);
#ifdef __cplusplus
}
#endif

#endif

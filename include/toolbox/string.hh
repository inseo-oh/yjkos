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

size_t strlen(char const *s);

int strcmp(char const *s1, char const *s2);

int strncmp(char const *s1, char const *s2, size_t n);

char *strchr(char const *s, int c);

char *strrchr(char const *s, int c);

char *strdup(char const *s);

} // namespace string

} // namespace tb

#endif

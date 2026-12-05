/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

/** @file */
#ifndef YJKERNEL_KERNEL_LIB_H__
#define YJKERNEL_KERNEL_LIB_H__
#include <stdbool.h>
#include <stddef.h>

/* string *********************************************************************/

/**
 * Allocates and returns a copy of a null-terminated string.
 * @param s String to copy. It must be null-terminated.
 * @return Pointer to the copy, or NULL if allocation fails. Release it with `delete[]`.
 */
char *kstrdup(char const *s);

#endif

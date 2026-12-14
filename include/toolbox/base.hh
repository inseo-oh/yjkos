/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef YJKOS_TOOLBOX_BASE_HH__
#define YJKOS_TOOLBOX_BASE_HH__
#include <printf-4.2.1/printf.h>
#include <stdbool.h>
#include <stddef.h>

/** Restricts a pointer parameter to non-overlapping memory. */
#define TB_RESTRICT __restrict__
/** Returns the alignment requirement of `type`. */
#define TB_ALIGNOF(type) __alignof__(type)

#undef printf
#undef snprintf
#undef vsnprintf
#undef vprintf
/** Prints formatted text. */
#define tb_printf printf_
/** Prints formatted text to a buffer. */
#define tb_snprintf snprintf_
/** Prints formatted text from a `va_list` to a buffer. */
#define tb_vsnprintf vsnprintf_
/** Prints formatted text using arguments from a `va_list`. */
#define tb_vprintf vprintf_

#endif

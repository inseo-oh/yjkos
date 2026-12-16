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

#define TB_RESTRICT __restrict__
#define TB_ALIGNOF(type) __alignof__(type)

#undef printf
#undef snprintf
#undef vsnprintf
#undef vprintf
#define tb_printf printf_
#define tb_snprintf snprintf_
#define tb_vsnprintf vsnprintf_
#define tb_vprintf vprintf_

#endif

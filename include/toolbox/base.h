// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once
#include <printf-4.2.1/printf.h>
#include <stdbool.h>
#include <stddef.h>

#define restrict __restrict__
#define ALIGNOF(type) __alignof__(type)

#undef printf
#undef snprintf
#undef vsnprintf
#undef vprintf
#define printf printf_
#define snprintf snprintf_
#define vsnprintf vsnprintf_
#define vprintf vprintf_

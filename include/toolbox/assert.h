// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once
#include <toolbox/base.h>

[[noreturn]] void assert_fail(char const *expr, char const *file, int line);

#define assert(expr) \
    ((expr) ? (void)0 : assert_fail(#expr, __FILE__, __LINE__))

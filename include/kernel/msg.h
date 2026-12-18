// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once

#include <kernel/core.h>
#include <stdarg.h>
#include <stdint.h>
#include <toolbox/base.h>

typedef struct MSG {
    char const *prefix_;
} MSG;
void msg_emit(MSG const *self, char const *fmt, ...);
#define msg(...) msg_emit(&msg, __VA_ARGS__)

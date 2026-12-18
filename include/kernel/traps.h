// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once
#include <kernel/hal.h>
#include <kernel/result.h>

typedef void(TRAP_CALLBACK)(int trap_num, HAL_TRAP_FRAME *frame);

#ifdef YJKERNEL_SOURCE
// Only one handler may be registered for each trap number.
RESULT traps_register_handler(int trap_num, TRAP_CALLBACK *callback);
void traps_trap(int trap_num, HAL_TRAP_FRAME *frame);
void traps_show(void);
#endif

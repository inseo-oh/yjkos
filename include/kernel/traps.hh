// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once
#include <kernel/hal.hh>
#include <kernel/result.hh>

namespace krnl {

typedef void(TRAP_CALLBACK)(int trap_num, hal::TRAP_FRAME *frame);

#ifdef YJKERNEL_SOURCE
// Only one handler may be registered for each trap number.
RESULT traps_register_handler(int trap_num, TRAP_CALLBACK *callback);
extern "C" void traps_trap(int trap_num, hal::TRAP_FRAME *frame);
void traps_show(void);
#endif

} // namespace krnl

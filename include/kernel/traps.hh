/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef INCLUDE_KERNEL_TRAPS_HH__
#define INCLUDE_KERNEL_TRAPS_HH__
#include <kernel/hal.hh>
#include <kernel/result.hh>

namespace krnl {

/** Callback invoked when a trap occurs. */
typedef void(TRAP_CALLBACK)(int trap_num, hal::TRAP_FRAME *frame);

#ifdef YJKERNEL_SOURCE
RESULT traps_register_handler(int trap_num, TRAP_CALLBACK *callback);
extern "C" void traps_trap(int trap_num, hal::TRAP_FRAME *frame);
void traps_show(void);
#endif

} // namespace krnl

#endif

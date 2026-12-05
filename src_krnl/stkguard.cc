/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <kernel/kernel.hh>
#include <stdint.h>

#define STACK_CHECK_GUARD_MAGIC 0x7afebade

uintptr_t __stack_chk_guard = STACK_CHECK_GUARD_MAGIC;

extern "C" void __stack_chk_fail(void) {
    krnl::system::panic("stack smashing detected");
    while (1)
        ;
}

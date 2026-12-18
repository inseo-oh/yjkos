// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include <kernel/core.h>
#include <stdint.h>

static const int stack_check_guard_magic = 0x7afebade;

uintptr_t __stack_chk_guard = stack_check_guard_magic;

void __stack_chk_fail(void) {
    panic("stack smashing detected");
    while (1)
        ;
}

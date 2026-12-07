/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <stdint.h>
#include <toolbox/base.hh>

static const int stack_check_guard_magic = 0x7afebade;

uintptr_t __stack_chk_guard = stack_check_guard_magic;

extern "C" void __stack_chk_fail(void) {
    tb_printf("stack smashing detected");
    while (1) {
    }
}

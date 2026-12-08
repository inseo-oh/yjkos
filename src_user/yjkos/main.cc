/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "ps2.hh"
#include <toolbox/base.hh>
#include <user/system.hh>
#include <user/term.hh>

extern "C" void _start(void) {
    u::term::init();
    tb_printf("Starting YJK/OS...\n");
    tb_printf("C:\\>");
    u::term::flush();
    u::ps2::init();

    while (1) {
        u::ps2::check_and_handle_irqs();
    }
}

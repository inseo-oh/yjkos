/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <toolbox.hh>
#include <user/yjkos.hh>

extern "C" void _start(void) {
    u::term::init();
    tb_printf("Starting YJK/OS...\n");
    tb_printf("C:\\>");
    u::term::flush();

    while (1) {
    }
}

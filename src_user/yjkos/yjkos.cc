/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <toolbox.hh>
#include <userspace/yjkos.hh>

extern "C" void _start(void) {
    term_init();
    tb_printf("Starting YJK/OS...\n");
    tb_printf("C:\\>");
    term_flush();

    while (1) {
    }
}
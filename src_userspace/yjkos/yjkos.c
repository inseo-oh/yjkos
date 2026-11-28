/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <toolbox.h>
#include <userspace/yjkos.h>

void _start(void) {
    term_init();
    tb_printf("Starting YJK/OS...\n");
    tb_printf("C:\\>");
    term_flush();

    while (1) {
    }
}
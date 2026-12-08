/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "kbd.hh"
#include "ps2.hh"
#include <toolbox/base.hh>
#include <user/system.hh>
#include <user/term.hh>

static void test_keyboard_events(void) {
    u::kbd::KEY_EVENT event;
    while (u::kbd::pull_event(&event)) {
        if (event.chr != '\0' && event.is_down) {
            char text[] = {event.chr, '\0'};
            u::term::write(text);
            u::term::flush();
        } else if (event.chr == '\0') {
            tb_printf("[key %u %s]\n", (unsigned)event.key, event.is_down ? "down" : "up");
            u::term::flush();
        }
    }
}

extern "C" void _start(void) {
    u::term::init();
    tb_printf("Starting YJK/OS...\n");
    tb_printf("C:\\>");
    u::term::flush();
    u::ps2::init();
    tb_printf("\nKeyboard test: type to echo; special keys print their key ID.\n");
    u::term::flush();

    while (1) {
        u::ps2::check_and_handle_irqs();
        test_keyboard_events();
    }
}

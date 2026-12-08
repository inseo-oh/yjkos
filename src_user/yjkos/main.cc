/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "command/command.hh"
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
    u::term::flush();
    u::ps2::init();
    u::term::flush();
    u::command::run();
    while (1) {
    }
}

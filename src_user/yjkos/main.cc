/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "command/command.hh"
#include "disk.hh"
#include "diskata.hh"
#include "kbd.hh"
#include "ps2.hh"
#include <stdint.h>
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

typedef void (*USER_CONSTRUCTOR)(void);

extern "C" {
extern USER_CONSTRUCTOR __user_ctors_begin__[];
extern USER_CONSTRUCTOR __user_ctors_end__[];
extern USER_CONSTRUCTOR __user_init_array_begin__[];
extern USER_CONSTRUCTOR __user_init_array_end__[];
}

static void run_constructors(void) {
    USER_CONSTRUCTOR *ctor = __user_ctors_end__;
    while (ctor > __user_ctors_begin__) {
        ctor--;
        if (*ctor != 0 && (uintptr_t)*ctor != (uintptr_t)-1) {
            (*ctor)();
        }
    }

    for (ctor = __user_init_array_begin__; ctor < __user_init_array_end__; ++ctor) {
        if (*ctor != 0) {
            (*ctor)();
        }
    }
}

extern "C" void _start(void) {
    run_constructors();
    u::term::init();
    tb_printf("Starting YJK/OS...\n");
    u::term::flush();
    u::ps2::init();
    u::diskata::init();
    u::disk::discover_partitions();
    u::term::flush();
    u::command::run();
    while (1) {
    }
}

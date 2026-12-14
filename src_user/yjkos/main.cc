/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "command/command.hh"
#include "disk.hh"
#include "diskata.hh"
#include "fs.hh"
#include "fs_fat.hh"
#include "kbd.hh"
#include "ps2.hh"
#include <kernel/result.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.hh>
#include <toolbox/base.hh>
#include <toolbox/ctors.hh>
#include <toolbox/string.hh>
#include <user/system.hh>
#include <user/term.hh>
#include <vector.hh>

extern "C" void _start(void) {
    tb::run_constructors();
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

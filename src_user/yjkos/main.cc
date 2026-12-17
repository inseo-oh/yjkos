// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include "cmd_parser.hh"
#include "command/command.hh"
#include "disk.hh"
#include "disk_ata.hh"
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
    u::disk_ata::init();
    u::disk::discover_partitions();
    u::term::flush();
    u::command::run();
    while (1) {
    }
}

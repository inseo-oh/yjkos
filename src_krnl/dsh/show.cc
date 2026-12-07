/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "cmds.hh"
#include <kernel/diagsh.hh>
#include <kernel/hal.hh>
#include <kernel/result.hh>
#include <kernel/mem/vmm.hh>
#include <kernel/handles.hh>
#include <kernel/heap.hh>
#include <kernel/core.hh>
#include <kernel/traps.hh>
#include <kernel/mem/pmm.hh>
#include <kernel/tasks/sched.hh>
#include <toolbox/base.hh>
#include <toolbox/string.hh>

static KEYWORD s_keywords[] = {
    {"pmemory", "Physical memory"},
    {"vmemory", "Virtual memory"},
    {"heap", "Kernel heap"},
    {"scheduler", "Task scheduler"},
    {"ticktime", "Ticktime value"},
    {"handles", "Userspace handles"},
    {"traps", "Exception/Interrupt traps"},
};

static krnl::RESULT parameter(COMPLETABLE_HEADER **param_out, ARG_LIST const &args, long arg_index) {
    (void)args;
    (void)arg_index;
    switch (arg_index) {
    case 0:
        return keyword_parameter(param_out, s_keywords);
    }

    *param_out = NULL;
    return krnl::RESULT_OK;
}

static void execute(ARG_LIST const &args) {
    if (args.len() < 1) {
        tb_printf("Usage: show <type>\n");
        return;
    }
    if (tb::string::strcmp(args[0], "pmemory") == 0) {
        krnl::pmm::show();
    } else if (tb::string::strcmp(args[0], "vmemory") == 0) {
        krnl::vmm::show();
    } else if (tb::string::strcmp(args[0], "heap") == 0) {
        krnl::heap_show();
    } else if (tb::string::strcmp(args[0], "scheduler") == 0) {
        krnl::sched::show();
    } else if (tb::string::strcmp(args[0], "traps") == 0) {
        krnl::traps_show();
    } else if (tb::string::strcmp(args[0], "handles") == 0) {
        krnl::handles_show();
    } else if (tb::string::strcmp(args[0], "ticktime") == 0) {
        long total_msecs = krnl::load_ticktime();

        long total_secs = total_msecs / 1000;
        int msecs = total_msecs % 1000;

        long total_mins = total_secs / 60;
        int secs = total_secs % 60;

        long total_hours = total_mins / 60;
        int mins = total_mins % 60;

        long total_days = total_hours / 24;
        int hours = total_hours % 24;

        tb_printf(
            "%08lx %ld days %02d:%02d:%02d %dms\n",
            (long)krnl::load_ticktime(), total_days, hours, mins, secs, msecs);
    }
}

COMMAND diagshell_show = {
    "show",
    "Shows information about kernel",
    parameter,
    execute,
};

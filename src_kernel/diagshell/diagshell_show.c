/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "diagshell_cmds.h"
#include <kernel/diagshell.h>
#include <kernel/hal.h>
#include <kernel/kernel.h>
#include <kernel/mem.h>
#include <kernel/tasks.h>
#include <toolbox.h>

static KEYWORD s_keywords[] = {
    {"pmemory", "Physical memory"},
    {"vmemory", "Virtual memory"},
    {"kmalloc", "Kernel malloc"},
    {"scheduler", "Task scheduler"},
    {"ticktime", "Ticktime value"},
    {"handles", "Userspace handles"},
    {"traps", "Exception/Interrupt traps"},
};

static RESULT parameter(COMPLETABLE_HEADER **param_out, char **args, long args_len, long arg_index) {
    (void)args;
    (void)args_len;
    (void)arg_index;
    switch (arg_index) {
    case 0:
        return keyword_parameter(param_out, s_keywords);
    }

    *param_out = NULL;
    return RESULT_OK;
}

static void execute(char *args[], long args_len) {
    (void)args;
    (void)args_len;
    if (args_len < 1) {
        tb_printf("Usage: show <type>\n");
    }
    if (tb_strcmp(args[0], "pmemory") == 0) {
        pmm_show();
    } else if (tb_strcmp(args[0], "vmemory") == 0) {
        vmm_show();
    } else if (tb_strcmp(args[0], "kmalloc") == 0) {
        kmalloc_show();
    } else if (tb_strcmp(args[0], "scheduler") == 0) {
        sched_show();
    } else if (tb_strcmp(args[0], "traps") == 0) {
        traps_show();
    } else if (tb_strcmp(args[0], "handles") == 0) {
        handles_show();
    } else if (tb_strcmp(args[0], "ticktime") == 0) {
        long long total_msecs = ticktime_load();

        long long total_secs = total_msecs / 1000;
        int msecs = total_msecs % 1000;

        long long total_mins = total_secs / 60;
        int secs = total_secs % 60;

        long long total_hours = total_mins / 60;
        int mins = total_mins % 60;

        long long total_days = total_hours / 24;
        int hours = total_hours % 24;

        tb_printf(
            "%08llx %lld days %02d:%02d:%02d %dms\n",
            (long long)ticktime_load(), total_days, hours, mins, secs, msecs);
    }
}

COMMAND diagshell_show = {
    .name = "show",
    .help = "Shows information about kernel",
    .parameter = parameter,
    .execute = execute,
};

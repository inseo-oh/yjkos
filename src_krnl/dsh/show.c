// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include "cmds.h"
#include <kernel/core.h>
#include <kernel/diagsh.h>
#include <kernel/hal.h>
#include <kernel/handles.h>
#include <kernel/heap.h>
#include <kernel/mem/pmm.h>
#include <kernel/mem/vmm.h>
#include <kernel/result.h>
#include <kernel/tasks/sched.h>
#include <kernel/traps.h>
#include <toolbox/base.h>
#include <string.h>

static KEYWORD s_keywords[] = {
    {"pmemory", "Physical memory"},
    {"vmemory", "Virtual memory"},
    {"heap", "Kernel heap"},
    {"scheduler", "Task scheduler"},
    {"uptime", "System uptime"},
    {"handles", "Userspace handles"},
    {"traps", "Exception/Interrupt traps"},
};

static RESULT param(COMPLETION_PROVIDER **completion_provider_out, ARG_LIST const *args, long arg_idx) {
    (void)args;
    (void)arg_idx;
    switch (arg_idx) {
    case 0:
        return make_keyword_param(completion_provider_out, s_keywords, sizeof(s_keywords) / sizeof(s_keywords[0]));
    }

    *completion_provider_out = NULL;
    return RESULT_OK;
}

static void execute(ARG_LIST const *args) {
    if (args->values.len < 1) {
        printf("Usage: show <type>\n");
        return;
    }
    if (strcmp(arg_list_at(args, 0), "pmemory") == 0) {
        pmm_show();
    } else if (strcmp(arg_list_at(args, 0), "vmemory") == 0) {
        vmm_show();
    } else if (strcmp(arg_list_at(args, 0), "heap") == 0) {
        heap_show();
    } else if (strcmp(arg_list_at(args, 0), "scheduler") == 0) {
        sched_show();
    } else if (strcmp(arg_list_at(args, 0), "traps") == 0) {
        traps_show();
    } else if (strcmp(arg_list_at(args, 0), "handles") == 0) {
        handles_show();
    } else if (strcmp(arg_list_at(args, 0), "uptime") == 0) {
        long total_ms = get_uptime_ms();

        long total_secs = total_ms / 1000;
        int ms = total_ms % 1000;

        long total_mins = total_secs / 60;
        int secs = total_secs % 60;

        long total_hours = total_mins / 60;
        int mins = total_mins % 60;

        long total_days = total_hours / 24;
        int hours = total_hours % 24;

        printf(
            "%08lx %ld days %02d:%02d:%02d %dms\n",
            (long)get_uptime_ms(), total_days, hours, mins, secs, ms);
    }
}

CMD dsh_show = {
    "show",
    "Shows information about kernel",
    param,
    execute,
};

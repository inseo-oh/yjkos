/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "diagshell_cmds.h"
#include <kernel/diagshell.h>
#include <kernel/hal.h>
#include <kernel/kernel.h>

static KEYWORD s_keywords[] = {
    {"pmemory", "Physical memory"},
    {"vmemory", "Virtual memory"},
    {"hmemory", "Kernel heap memory"},
    {"scheduler", "Task scheduler"},
    {"ticktime", "Ticktime value"},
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
        kprintf("Usage: show <type>\n");
    }
}

COMMAND diagshell_show = {
    .name = "show",
    .help = "Shows information about kernel",
    .parameter = parameter,
    .execute = execute,
};

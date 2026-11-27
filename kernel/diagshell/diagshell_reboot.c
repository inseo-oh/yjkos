/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "diagshell_cmds.h"
#include <kernel/diagshell.h>
#include <kernel/hal.h>
#include <kernel/kernel.h>

static RESULT parameter(COMPLETABLE_HEADER **param_out, char **args, long args_len, long arg_index) {
    (void)args;
    (void)args_len;
    (void)arg_index;
    *param_out = NULL;
    return RESULT_OK;
}

static void execute(char *args[], long args_len) {
    (void)args;
    (void)args_len;
    hal_reboot();
}

COMMAND diagshell_reboot = {
    .name = "reboot",
    .help = "Reboots the system",
    .parameter = parameter,
    .execute = execute,
};

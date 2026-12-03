/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "diagshell_cmds.hh"
#include <kernel/diagshell.hh>
#include <kernel/hal.hh>
#include <kernel/kernel.hh>

static RESULT parameter(COMPLETABLE_HEADER **param_out, ARG_LIST const &args, long arg_index) {
    (void)args;
    (void)arg_index;
    *param_out = NULL;
    return RESULT_OK;
}

static void execute(ARG_LIST const &args) {
    (void)args;
    hal_reboot();
}

COMMAND diagshell_reboot = {
    "reboot",
    "Reboots the system",
    parameter,
    execute,
};

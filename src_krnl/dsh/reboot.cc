/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "cmds.hh"
#include <kernel/diagsh.hh>
#include <kernel/hal.hh>
#include <kernel/kernel.hh>

static krnl::RESULT parameter(COMPLETABLE_HEADER **param_out, ARG_LIST const &args, long arg_index) {
    (void)args;
    (void)arg_index;
    *param_out = NULL;
    return krnl::RESULT_OK;
}

static void execute(ARG_LIST const &args) {
    (void)args;
    krnl::hal::system::reboot();
}

COMMAND diagshell_reboot = {
    "reboot",
    "Reboots the system",
    parameter,
    execute,
};

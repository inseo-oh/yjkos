/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "cmds.hh"
#include <kernel/diagsh.hh>
#include <kernel/hal.hh>
#include <kernel/result.hh>

static krnl::RESULT param(COMPLETION_PROVIDER **completion_provider_out, ARG_LIST const &args, long arg_idx) {
    (void)args;
    (void)arg_idx;
    *completion_provider_out = NULL;
    return krnl::RESULT_OK;
}

static void execute(ARG_LIST const &args) {
    (void)args;
    krnl::hal::system_reboot();
}

CMD dsh_reboot = {
    "reboot",
    "Reboots the system",
    param,
    execute,
};

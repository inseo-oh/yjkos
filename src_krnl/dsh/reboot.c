// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include "cmds.h"
#include <kernel/diagsh.h>
#include <kernel/hal.h>
#include <kernel/result.h>

static RESULT param(COMPLETION_PROVIDER **completion_provider_out, ARG_LIST const *args, long arg_idx) {
    (void)args;
    (void)arg_idx;
    *completion_provider_out = NULL;
    return RESULT_OK;
}

static void execute(ARG_LIST const *args) {
    (void)args;
    hal_system_reboot();
}

CMD dsh_reboot = {
    "reboot",
    "Reboots the system",
    param,
    execute,
};

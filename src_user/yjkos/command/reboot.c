// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include "cmds.h"
#include "toolbox/base.h"
#include <string.h>
#include <kernel/result.h>
#include <stddef.h>
#include <stdint.h>
#include <user/syscall.h>

static RESULT param(COMPLETION_PROVIDER **completion_provider_out, ARG_LIST const *args, long arg_idx) {
    (void)args;
    (void)arg_idx;
    *completion_provider_out = NULL;
    switch (arg_idx) {
    case 0:
        static KEYWORD const help_keywords[] = {{"/?", "Shows help"}};
        make_keyword_param(completion_provider_out, help_keywords, sizeof(help_keywords) / sizeof(help_keywords[0]));
        break;
    }
    return RESULT_OK;
}

static void execute(ARG_LIST const *args) {
    (void)args;

    if (args->values.len > 0 && strcmp(args->values.data[0], "/?") == 0) {
        printf("This command reboots the computer\n");
        return;
    }

    const uint16_t KBC_DATA = 0x60;
    const uint16_t KBC_CTRL = 0x64; // Control register(OUT) / Status port(IN)

    const unsigned KBC_OUTPUT_BUF_FULL = 1 << 0;
    const unsigned KBC_INPUT_BUF_FULL = 1 << 1;
    const unsigned KBC_RESET_SYSTEM = 0xfe; // Reset command

    while (1) {
        if (syscall_io_in8(KBC_CTRL) & KBC_OUTPUT_BUF_FULL) {
            syscall_io_in8(KBC_DATA);
        }
        if (!(syscall_io_in8(KBC_CTRL) & KBC_INPUT_BUF_FULL)) {
            break;
        }
    }
    syscall_io_out8(KBC_CTRL, KBC_RESET_SYSTEM);
}

CMD cmd_reboot = {
    "reboot",
    "Reboots the system",
    param,
    execute,
};

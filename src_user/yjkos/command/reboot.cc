/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "cmds.hh"
#include <kernel/result.hh>
#include <stddef.h>
#include <stdint.h>
#include <user/syscall.hh>

static krnl::RESULT parameter(COMPLETABLE_HEADER **param_out, ARG_LIST const &args, long arg_index) {
    (void)args;
    (void)arg_index;
    *param_out = NULL;
    return krnl::RESULT_OK;
}

static void execute(ARG_LIST const &args) {
    (void)args;
    const uint16_t KBC_DATA = 0x60;
    const uint16_t KBC_CTRL = 0x64; /* Control register(OUT) / Status port(IN) */

    const unsigned KBC_OUTPUT_BUFFER_FULL = 1 << 0;
    const unsigned KBC_INPUT_BUFFER_FULL = 1 << 1;
    const unsigned KBC_RESET_SYSTEM = 0xfe; /* Reset command */

    while (1) {
        if (u::syscall::io_in8(KBC_CTRL) & KBC_OUTPUT_BUFFER_FULL) {
            u::syscall::io_in8(KBC_DATA);
        }
        if (!(u::syscall::io_in8(KBC_CTRL) & KBC_INPUT_BUFFER_FULL)) {
            break;
        }
    }
    u::syscall::io_out8(KBC_CTRL, KBC_RESET_SYSTEM);
}

COMMAND diagshell_reboot = {
    "reboot",
    "Reboots the system",
    parameter,
    execute,
};

/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

#include <kernel/core.hh>
#include <kernel/msg.hh>
#include <stdarg.h>
#include <stdint.h>
#include <toolbox/base.hh>

void krnl::MSG::operator()(char const *fmt, ...) const {
    uint64_t ticktime = krnl::load_ticktime();
    long msecs = ticktime % 1000;
    long secs = ticktime / 1000;

    tb_printf("[%6ld.%03ld] %s: ", secs, msecs, prefix_);

    va_list ap;
    va_start(ap, fmt);
    tb_vprintf(fmt, ap);
    va_end(ap);

    tb_printf("\n");
}

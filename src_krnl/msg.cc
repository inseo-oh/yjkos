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
    uint64_t uptime_ms = krnl::get_uptime_ms();
    long ms = uptime_ms % 1000;
    long secs = uptime_ms / 1000;

    tb_printf("[%6ld.%03ld] %s: ", secs, ms, prefix_);

    va_list ap;
    va_start(ap, fmt);
    tb_vprintf(fmt, ap);
    va_end(ap);

    tb_printf("\n");
}

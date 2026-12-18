// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include <kernel/core.h>
#include <kernel/msg.h>
#include <stdarg.h>
#include <stdint.h>
#include <toolbox/base.h>

void msg_emit(MSG const *self, char const *fmt, ...) {
    uint64_t uptime_ms = get_uptime_ms();
    long ms = uptime_ms % 1000;
    long secs = uptime_ms / 1000;

    printf("[%6ld.%03ld] %s: ", secs, ms, self->prefix_);

    va_list ap;
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);

    printf("\n");
}

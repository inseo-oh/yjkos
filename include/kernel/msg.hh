/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

/** @file */
#ifndef YJKERNEL_KERNEL_MSG_H__
#define YJKERNEL_KERNEL_MSG_H__

#include <kernel/core.hh>
#include <stdarg.h>
#include <stdint.h>
#include <toolbox/base.hh>

namespace krnl {

/** Writes formatted diagnostic messages with a fixed prefix. */
struct MSG {
    char const *prefix_; /**< Prefix prepended to every message. */
    /**
     * Creates a message writer using `prefix` for every output.
     * @param prefix Text prepended to every message.
     */
    explicit MSG(char const *prefix) : prefix_(prefix) {}

    /**
     * Writes a formatted diagnostic message.
     * @param fmt printf-style format string and its matching arguments.
     */
    void operator()(char const *fmt, ...) const;
};

} // namespace krnl

#endif

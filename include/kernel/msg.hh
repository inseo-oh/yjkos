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

struct MSG {
    char const *prefix_;
    explicit MSG(char const *prefix) : prefix_(prefix) {}

    void operator()(char const *fmt, ...) const;
};

} // namespace krnl

#endif

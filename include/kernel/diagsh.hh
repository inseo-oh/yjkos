/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

/** @file */
#ifndef YJKERNEL_KERNEL_DIAGSH_H__
#define YJKERNEL_KERNEL_DIAGSH_H__

/** Starts diagnostic shell */
namespace krnl {
namespace dsh {
void run(void) __attribute__((noreturn));
}
} // namespace krnl

#endif

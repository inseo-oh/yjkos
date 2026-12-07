/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

/** @file */
#ifndef YJKERNEL_KERNEL_DIAGSH_H__
#define YJKERNEL_KERNEL_DIAGSH_H__

namespace krnl {

namespace dsh {

/** Starts diagnostic shell */
void run(void) __attribute__((noreturn));

} // namespace dsh

} // namespace krnl

#endif

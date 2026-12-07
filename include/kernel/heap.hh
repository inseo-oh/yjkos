/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef INCLUDE_KERNEL_HEAP_HH__
#define INCLUDE_KERNEL_HEAP_HH__
#include <kernel/result.hh>

namespace krnl {

#ifdef YJKERNEL_SOURCE
/** Expands the kernel heap using additional physical memory. */
RESULT heap_expand(void);
/** Displays kernel heap information. */
void heap_show(void);
#endif

} // namespace krnl

#endif

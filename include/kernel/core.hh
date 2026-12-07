/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef INCLUDE_KERNEL_CORE_HH__
#define INCLUDE_KERNEL_CORE_HH__
#include <kernel/result.hh>
#include <stdint.h>

namespace krnl {

#ifdef YJKERNEL_SOURCE
void kmain(void) __attribute__((noreturn));
char const *strerror(RESULT result);
void halt_cpu(void) __attribute__((noreturn));
void panic(char const *msg) __attribute__((noreturn));
uint64_t load_ticktime(void);
void increment_ticktime(void);
#endif

} // namespace krnl

#endif

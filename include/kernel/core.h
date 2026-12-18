// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once
#include <kernel/result.h>
#include <stdint.h>

#ifdef YJKERNEL_SOURCE
void kmain(void) __attribute__((noreturn));
void halt_cpu(void) __attribute__((noreturn));
void panic(char const *msg) __attribute__((noreturn));
uint64_t get_uptime_ms(void);
void increment_uptime_ms(void);
#endif

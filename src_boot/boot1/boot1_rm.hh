// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once
#include <stdint.h>

extern "C" void enter_pm(uint32_t entrypoint, uint32_t mem_size, uint32_t conventional_mem_top) __attribute__((noreturn));

void gdt_init(void);
void gdt_load(void);

extern const uint16_t gdt_kernel_cs;
extern const uint16_t gdt_kernel_ds;

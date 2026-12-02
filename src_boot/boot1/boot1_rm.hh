/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

/** @file */
#ifndef YJKERNEL_BOOT1_RM_H__
#define YJKERNEL_BOOT1_RM_H__
#include <stdint.h>

/** Enters protected mode */
extern "C" void enter_pm(uint32_t program_len, uint32_t memory_size) __attribute__((noreturn));

/** Initializes the global descriptor table. */
void gdt_init(void);
/** Loads the global descriptor table. */
void gdt_load(void);

/** Kernel code segment selector. */
extern const uint16_t gdt_kernel_cs;
/** Kernel data segment selector. */
extern const uint16_t gdt_kernel_ds;

#endif

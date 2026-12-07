/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef INCLUDE_KERNEL_SYSCALL_HH__
#define INCLUDE_KERNEL_SYSCALL_HH__
#include <stdint.h>

namespace krnl {

namespace syscall {

/** Maximum number of arguments in a system call. */
static const uint32_t max_param_count = 4;
/** Writes a character to the console. */
static const uint32_t write_char = 0x00;
/** Allocates a virtual memory object. */
static const uint32_t vmm_alloc_object = 0x01;
/** Allocates a virtual memory object at a specified address. */
static const uint32_t vmm_alloc_object_at = 0x02;
/** Frees a virtual memory object. */
static const uint32_t vmm_free = 0x03;
/** Writes an 8-bit value to an I/O port. */
static const uint32_t io_out8 = 0x04;
/** Writes a 16-bit value to an I/O port. */
static const uint32_t io_out16 = 0x05;
/** Writes a 32-bit value to an I/O port. */
static const uint32_t io_out32 = 0x06;
/** Reads an 8-bit value from an I/O port. */
static const uint32_t io_in8 = 0x07;
/** Reads a 16-bit value from an I/O port. */
static const uint32_t io_in16 = 0x08;
/** Reads a 32-bit value from an I/O port. */
static const uint32_t io_in32 = 0x09;
/** Reads the system time in milliseconds. */
static const uint32_t get_ticktime = 0x0a;
/** Returns and clears pending PIC IRQs selected by a bitmask. */
static const uint32_t pic_poll_irq = 0x0b;

} // namespace syscall

/** Input values decoded from a system call trap frame. */
typedef struct {
    uint32_t func;                              /**< System call selector. */
    uint32_t args[syscall::max_param_count]; /**< System call arguments. */
} SYSCALL_INPUT;

#ifdef YJKERNEL_SOURCE
/** Registers the system call trap handler. */
void syscall_init(void);
#endif

} // namespace krnl

#endif

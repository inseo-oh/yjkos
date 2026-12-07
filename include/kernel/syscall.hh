/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef INCLUDE_KERNEL_SYSCALL_HH__
#define INCLUDE_KERNEL_SYSCALL_HH__
#include <stdint.h>

/** Maximum number of arguments in a system call. */
#define SYSCALL_MAX_PARAM_COUNT 4
/** Writes a character to the console. */
#define SYSCALL_WRITE_CHAR 0x00
/** Allocates a virtual memory object. */
#define SYSCALL_VMM_ALLOC_OBJECT 0x01
/** Allocates a virtual memory object at a specified address. */
#define SYSCALL_VMM_ALLOC_OBJECT_AT 0x02
/** Frees a virtual memory object. */
#define SYSCALL_VMM_FREE 0x03
/** Writes an 8-bit value to an I/O port. */
#define SYSCALL_IO_OUT8 0x04
/** Writes a 16-bit value to an I/O port. */
#define SYSCALL_IO_OUT16 0x05
/** Writes a 32-bit value to an I/O port. */
#define SYSCALL_IO_OUT32 0x06
/** Reads an 8-bit value from an I/O port. */
#define SYSCALL_IO_IN8 0x07
/** Reads a 16-bit value from an I/O port. */
#define SYSCALL_IO_IN16 0x08
/** Reads a 32-bit value from an I/O port. */
#define SYSCALL_IO_IN32 0x09
/** Reads the system time in milliseconds. */
#define SYSCALL_GET_TICKTIME 0x0a
/** Returns and clears pending PIC IRQs selected by a bitmask. */
#define SYSCALL_PIC_POLL_IRQ 0x0b

namespace krnl {

/** Input values decoded from a system call trap frame. */
typedef struct {
    uint32_t func;                          /**< System call selector. */
    uint32_t args[SYSCALL_MAX_PARAM_COUNT]; /**< System call arguments. */
} SYSCALL_INPUT;

#ifdef YJKERNEL_SOURCE
/** Registers the system call trap handler. */
void syscall_init(void);
#endif

} // namespace krnl

#endif

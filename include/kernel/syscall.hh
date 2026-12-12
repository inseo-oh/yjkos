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

enum {
    MAX_PARAM_COUNT = 4,        /**< Maximum number of arguments in a system call. */
    WRITE_CHAR = 0x00,          /**< Writes a character to the console. */
    WRITE_CHARS = 0x01,         /**< Writes packed characters to the console (up to 4 characters). */
    VMM_ALLOC_OBJECT = 0x02,    /**< Allocates a virtual memory object. */
    VMM_ALLOC_OBJECT_AT = 0x03, /**< Allocates a virtual memory object at a specified address. */
    VMM_FREE = 0x04,            /**< Frees a virtual memory object. */
    IO_OUT8 = 0x05,             /**< Writes an 8-bit value to an I/O port. */
    IO_OUT16 = 0x06,            /**< Writes a 16-bit value to an I/O port. */
    IO_OUT32 = 0x07,            /**< Writes a 32-bit value to an I/O port. */
    IO_IN8 = 0x08,              /**< Reads an 8-bit value from an I/O port. */
    IO_IN16 = 0x09,             /**< Reads a 16-bit value from an I/O port. */
    IO_IN16_REP = 0x0a,         /**< Reads a sequence of 16-bit values from an I/O port. */
    IO_IN32 = 0x0b,             /**< Reads a 32-bit value from an I/O port. */
    GET_TICKTIME = 0x0c,        /**< Reads the system time in milliseconds. */
    PIC_POLL_IRQ = 0x0d,        /**< Returns and clears pending PIC IRQs selected by a bitmask. */
    PIC_UNMASK_IRQ = 0x0e       /**< Unmasks a PIC IRQ line. */
};

} // namespace syscall

/** Input values decoded from a system call trap frame. */
struct SYSCALL_INPUT {
    uint32_t func;                           /**< System call selector. */
    uint32_t args[syscall::MAX_PARAM_COUNT]; /**< System call arguments. */
};

#ifdef YJKERNEL_SOURCE
/** Registers the system call trap handler. */
void syscall_init(void);
#endif

} // namespace krnl

#endif

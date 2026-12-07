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
#define SYSCALL_WRITE_CHAR 0x00
#define SYSCALL_VMM_ALLOC_OBJECT 0x01
#define SYSCALL_VMM_ALLOC_OBJECT_AT 0x02
#define SYSCALL_VMM_FREE 0x03
#define SYSCALL_IO_OUT8 0x04
#define SYSCALL_IO_OUT16 0x05
#define SYSCALL_IO_OUT32 0x06
#define SYSCALL_IO_IN8 0x07
#define SYSCALL_IO_IN16 0x08
#define SYSCALL_IO_IN32 0x09
#define SYSCALL_GET_TICKTIME 0x0a

namespace krnl {

/** Input values decoded from a system call trap frame. */
typedef struct {
    uint32_t func;
    uint32_t args[SYSCALL_MAX_PARAM_COUNT];
} SYSCALL_INPUT;

#ifdef YJKERNEL_SOURCE
/** Registers the system call trap handler. */
void syscall_init(void);
#endif

} // namespace krnl

#endif

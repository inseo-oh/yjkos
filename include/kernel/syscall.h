// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once
#include <stdint.h>

enum {
    SYSCALL_MAX_ARG_COUNT = 4,
    SYSCALL_WRITE_CHAR = 0x00,
    SYSCALL_WRITE_CHARS = 0x01,
    SYSCALL_VMM_ALLOC_OBJ = 0x02,
    SYSCALL_VMM_ALLOC_OBJ_AT = 0x03,
    SYSCALL_VMM_FREE = 0x04,
    SYSCALL_IO_OUT8 = 0x05,
    SYSCALL_IO_OUT16 = 0x06,
    SYSCALL_IO_OUT32 = 0x07,
    SYSCALL_IO_IN8 = 0x08,
    SYSCALL_IO_IN16 = 0x09,
    SYSCALL_IO_IN16_REP = 0x0a,
    SYSCALL_IO_IN32 = 0x0b,
    SYSCALL_GET_UPTIME_MS = 0x0c,
    SYSCALL_PIC_POLL_IRQ = 0x0d,
    SYSCALL_PIC_UNMASK_IRQ = 0x0e,
    SYSCALL_LOAD_PROGRAM = 0x0f,

    SYSCALL_WRITE = 0x10,
};

typedef struct SYSCALL_INPUT {
    uint32_t syscall_num;
    uint32_t args[SYSCALL_MAX_ARG_COUNT];
} SYSCALL_INPUT;

#ifdef YJKERNEL_SOURCE
void syscall_init(void);
#endif

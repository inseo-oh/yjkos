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
    MAX_ARG_COUNT = 4,
    WRITE_CHAR = 0x00,
    WRITE_CHARS = 0x01,
    VMM_ALLOC_OBJ = 0x02,
    VMM_ALLOC_OBJ_AT = 0x03,
    VMM_FREE = 0x04,
    IO_OUT8 = 0x05,
    IO_OUT16 = 0x06,
    IO_OUT32 = 0x07,
    IO_IN8 = 0x08,
    IO_IN16 = 0x09,
    IO_IN16_REP = 0x0a,
    IO_IN32 = 0x0b,
    GET_UPTIME_MS = 0x0c,
    PIC_POLL_IRQ = 0x0d,
    PIC_UNMASK_IRQ = 0x0e
};

} // namespace syscall

struct SYSCALL_INPUT {
    uint32_t syscall_num;
    uint32_t args[syscall::MAX_ARG_COUNT];
};

#ifdef YJKERNEL_SOURCE
void syscall_init(void);
#endif

} // namespace krnl

#endif

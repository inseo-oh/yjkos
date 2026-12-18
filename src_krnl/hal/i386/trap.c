// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include "internal.h"
#include <kernel/core.h>
#include <kernel/hal.h>
#include <kernel/mem/vmm.h>
#include <kernel/msg.h>
#include <kernel/traps.h>
#include <stdint.h>
#include <toolbox/base.h>

static MSG msg = {.prefix_ = "i386/trap"};

void hal_trap_dump_frame(HAL_TRAP_FRAME const *frame) {
    msg(
        "eax=%08lx ebx=%08lx ecx=%08lx edx=%08lx esi=%08lx edi=%08lx\n",
        (unsigned long)frame->eax, (unsigned long)frame->ebx,
        (unsigned long)frame->ecx, (unsigned long)frame->edx,
        (unsigned long)frame->esi, (unsigned long)frame->edi);
    msg(
        "ebp=%08lx eip=%08lx efl=%08lx cs =%08lx ds =%08lx es =%08lx\n",
        (unsigned long)frame->ebp, (unsigned long)frame->eip,
        (unsigned long)frame->eflags, (unsigned long)frame->cs,
        (unsigned long)frame->ds, (unsigned long)frame->es);
    msg(
        "fs =%08lx gs =%08lx\n",
        (unsigned long)frame->fs, (unsigned long)frame->gs);
}

// Generic exception handler ===================================================

static void default_handler(int trap_num, HAL_TRAP_FRAME *frame) {
    msg(
        "fatal exception %d occured (error code %0lx)\n",
        trap_num, (unsigned long)frame->error_code);
    hal_trap_dump_frame(frame);
    halt_cpu();
}

// Page fault handler ==========================================================

enum {
    PF_FLAG_P = (1 << 0), // Present
    PF_FLAG_W = (1 << 1), // Write
    PF_FLAG_U = (1 << 2)  // User
};

static void page_fault_handler(int trap_num, HAL_TRAP_FRAME *frame) {
    (void)trap_num;
    uint32_t fault_addr = hal_i386_cpu_read_cr2();
    vmm_page_fault(
        (void *)fault_addr,
        (frame->error_code & PF_FLAG_P) != 0,
        (frame->error_code & PF_FLAG_W) != 0,
        (frame->error_code & PF_FLAG_U) != 0,
        frame);
}

// Initialization ==============================================================

void hal_i386_trap_init(void) {
    for (int i = 0; i < 32; i++) {
        switch (i) {
        case 14:
            traps_register_handler(i, page_fault_handler);
            break;
        default:
            traps_register_handler(i, default_handler);
            break;
        }
    }
}

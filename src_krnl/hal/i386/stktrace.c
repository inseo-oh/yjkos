// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include "internal.h"
#include <kernel/hal.h>
#include <kernel/msg.h>
#include <kernel/phys.h>
#include <kernel/result.h>
#include <stdint.h>
#include <toolbox/base.h>

static MSG msg = {.prefix_ = "i386/stktrace"};

typedef struct FUNC_STACK_FRAME {
    uint32_t prev_frame_addr;
    uint32_t eip;
} FUNC_STACK_FRAME;

static void print_stack_trace_from_frame(uint32_t frame_addr) {
    msg("Stack Trace:");
    while (frame_addr != 0) {
        FUNC_STACK_FRAME volatile *frame_ptr = (FUNC_STACK_FRAME volatile *)frame_addr;
        PHYS_PTR phys_ptr = (PHYS_PTR){.phys_addr = 0};
        RESULT res = hal_mmu_virt_to_phys(&phys_ptr, (void *)frame_ptr);
        if (res != RESULT_OK) {
            msg("  Stack frame at %#08lx inaccessible (%#x) - STOP", (unsigned long)frame_addr, res);
            break;
        }
        FUNC_STACK_FRAME frame;
        const volatile FUNC_STACK_FRAME *src = (const volatile FUNC_STACK_FRAME *)(frame_ptr);
        frame.prev_frame_addr = src->prev_frame_addr;
        frame.eip = src->eip;
        msg("  %#10lx", (unsigned long)frame.eip);
        frame_addr = frame.prev_frame_addr;
    }
}
void hal_stacktrace_for_trap_frame(HAL_TRAP_FRAME const *frame) {
    msg("pc: %#lx", (unsigned long)frame->eip);
    print_stack_trace_from_frame(frame->ebp);
}
void hal_stacktrace_for_current() {
    uint32_t frame;
    __asm__ volatile("mov %%ebp, (%0)" : "=r"(frame));
    print_stack_trace_from_frame(frame);
}

/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "internal.hh"
#include <kernel/hal.hh>
#include <kernel/msg.hh>
#include <kernel/phys.hh>
#include <kernel/result.hh>
#include <stdint.h>
#include <toolbox/base.hh>

static krnl::MSG msg("i386/stktrace");

struct FUNC_STACK_FRAME {
    uint32_t prev_frame_addr;
    uint32_t eip;
};

static void print_stack_trace_from_frame(uint32_t frame_addr) {
    msg("Stack Trace:");
    while (frame_addr != 0) {
        FUNC_STACK_FRAME volatile *frame_ptr = (FUNC_STACK_FRAME volatile *)frame_addr;
        krnl::PHYS_PTR phys_ptr = 0;
        krnl::RESULT res = krnl::hal::mmu_virt_to_phys(&phys_ptr, (void *)frame_ptr);
        if (res != krnl::RESULT_OK) {
            msg("  Stack frame at %#08lx inaccessible (%#x) - STOP", (unsigned long)frame_addr, res);
            break;
        }
        FUNC_STACK_FRAME frame;
        const volatile FUNC_STACK_FRAME *src = static_cast<const volatile FUNC_STACK_FRAME *>(frame_ptr);
        frame.prev_frame_addr = src->prev_frame_addr;
        frame.eip = src->eip;
        msg("  %#10lx", (unsigned long)frame.eip);
        frame_addr = frame.prev_frame_addr;
    }
}
void krnl::hal::stacktrace_for_trap_frame(krnl::hal::TRAP_FRAME const &frame) {
    msg("pc: %#lx", (unsigned long)frame.eip);
    print_stack_trace_from_frame(frame.ebp);
}
void krnl::hal::stacktrace_for_current() {
    uint32_t frame;
    __asm__ volatile("mov %%ebp, (%0)" : "=r"(frame));
    print_stack_trace_from_frame(frame);
}

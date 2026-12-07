/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "internal.hh"
#include <kernel/hal.hh>
#include <kernel/phys.hh>
#include <kernel/result.hh>
#include <stdint.h>
#include <toolbox/base.hh>

typedef struct {
    uint32_t next;
    uint32_t eip;
} FUNCTION_STACK_FRAME;

static void with_frame(uint32_t frame_addr) {
    tb_printf("Stack Trace:\n");
    while (frame_addr != 0) {
        FUNCTION_STACK_FRAME volatile *frame_ptr = (FUNCTION_STACK_FRAME volatile *)frame_addr;
        krnl::PHYS_PTR phys_ptr = 0;
        krnl::RESULT res = krnl::hal::mmu_virtual_to_physical(&phys_ptr, (void *)frame_ptr);
        if (res != krnl::RESULT_OK) {
            tb_printf("  Stack frame at %#08lx inaccessible (%#x) - STOP\n", (unsigned long)frame_addr, res);
            break;
        }
        FUNCTION_STACK_FRAME frame;
        const volatile FUNCTION_STACK_FRAME *src = static_cast<const volatile FUNCTION_STACK_FRAME *>(frame_ptr);
        frame.next = src->next;
        frame.eip = src->eip;
        tb_printf("  %#10lx\n", (unsigned long)frame.eip);
        frame_addr = frame.next;
    }
}
void krnl::hal::stacktrace_for_trap_frame(krnl::hal::TRAP_FRAME const *frame) {
    tb_printf("pc: %#lx\n", (unsigned long)frame->eip);
    with_frame(frame->ebp);
}
void krnl::hal::stacktrace_for_current() {
    uint32_t frame;
    __asm__ volatile("mov %%ebp, (%0)" : "=r"(frame));
    with_frame(frame);
}

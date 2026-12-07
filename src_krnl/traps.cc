/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <kernel/hal.hh>
#include <kernel/result.hh>
#include <kernel/traps.hh>
#include <kernel/mem/vmm.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.hh>
#include <toolbox/base.hh>
#include <vector.hh>

typedef struct {
    tb::VECTOR<krnl::TRAP_CALLBACK *> callbacks;
} TRAP_ENTRY;

static TRAP_ENTRY s_traps[YJKERNEL_ARCH_TRAP_COUNT];

krnl::RESULT krnl::traps_register_handler(int trap_num, krnl::TRAP_CALLBACK *callback) {
    enter_critical_section();
    tb_assert(trap_num < YJKERNEL_ARCH_TRAP_COUNT);
    TRAP_ENTRY *entry = &s_traps[trap_num];
    krnl::RESULT res = entry->callbacks.push(&callback);
    leave_critical_section();
    return res;
}
extern "C" void krnl::traps_trap(int trap_num, krnl::hal::TRAP_FRAME *frame) {
    krnl::TRAP_CALLBACK **callbacks = &s_traps[trap_num].callbacks[0];
    for (long j = 0; j < s_traps[trap_num].callbacks.len(); j++) {
        if (callbacks[j] != NULL) {
            callbacks[j](trap_num, frame);
        }
    }
}
void krnl::traps_show(void) {
    enter_critical_section();
    tb_printf("# Traps information\n");
    for (int i = 0; i < YJKERNEL_ARCH_TRAP_COUNT; i++) {
        TRAP_ENTRY const *entry = &s_traps[i];
        if (entry->callbacks.len() == 0) {
            continue;
        }
        tb_printf("+ Trap %d\n", i);
        for (long i = 0; i < entry->callbacks.len(); i++) {
            tb_printf("|-+ Callback %08lx]\n", (unsigned long)entry->callbacks[i]);
        }
    }
    leave_critical_section();
}

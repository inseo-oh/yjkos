/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <kernel/hal.h>
#include <kernel/kernel.h>
#include <kernel/mem.h>
#include <stdint.h>

typedef struct {
    TRAP_CALLBACK **callbacks;
    long callbacks_len;
} TRAP_ENTRY;

static TRAP_ENTRY s_traps[YJKERNEL_ARCH_TRAP_COUNT];

RESULT traps_register_handler(int trap_num, TRAP_CALLBACK callback) {
    enter_critical_section();
    tb_assert(trap_num < YJKERNEL_ARCH_TRAP_COUNT);
    TRAP_ENTRY *entry = &s_traps[trap_num];
    TRAP_CALLBACK **callbacks = krealloc_array(entry->callbacks, sizeof(*entry->callbacks), entry->callbacks_len + 1);
    if (callbacks == NULL) {
        leave_critical_section();
        return RESULT_ERR_NOT_ENOUGH_MEMORY;
    }
    entry->callbacks = callbacks;
    entry->callbacks_len++;
    entry->callbacks[entry->callbacks_len - 1] = callback;
    leave_critical_section();
    return RESULT_OK;
}
void traps_trap(int trap_num, HAL_TRAP_FRAME *frame) {
    TRAP_CALLBACK **callbacks = s_traps[trap_num].callbacks;
    for (long j = 0; j < s_traps[trap_num].callbacks_len; j++) {
        if (callbacks[j] != NULL) {
            callbacks[j](trap_num, frame);
        }
    }
}
void traps_show(void) {
    enter_critical_section();
    tb_printf("# Traps information\n");
    for (int i = 0; i < YJKERNEL_ARCH_TRAP_COUNT; i++) {
        TRAP_ENTRY const *entry = &s_traps[i];
        if (entry->callbacks_len == 0) {
            continue;
        }
        tb_printf("+ Trap %d\n", i);
        for (long i = 0; i < entry->callbacks_len; i++) {
            tb_printf("|-+ Callback %08llx]\n", (long long)(uintptr_t)entry->callbacks[i]);
        }
    }
    leave_critical_section();
}
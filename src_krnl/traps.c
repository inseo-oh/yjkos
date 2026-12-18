// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include <kernel/hal.h>
#include <kernel/mem/vmm.h>
#include <kernel/result.h>
#include <kernel/traps.h>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.h>
#include <toolbox/base.h>

typedef struct TRAP_ENTRY {
    TRAP_CALLBACK *callback;
} TRAP_ENTRY;

static TRAP_ENTRY s_traps[YJKERNEL_ARCH_TRAP_COUNT];

RESULT traps_register_handler(int trap_num, TRAP_CALLBACK *callback) {
    enter_critical_section();
    assert(trap_num < YJKERNEL_ARCH_TRAP_COUNT);
    TRAP_ENTRY *entry = &s_traps[trap_num];
    RESULT res;
    if (entry->callback != NULL || callback == NULL) res = RESULT_ERR_INVALID_ARG;
    else { entry->callback = callback; res = RESULT_OK; }
    leave_critical_section();
    return res;
}
void traps_trap(int trap_num, HAL_TRAP_FRAME *frame) {
    if (s_traps[trap_num].callback != NULL) s_traps[trap_num].callback(trap_num, frame);
}
void traps_show(void) {
    enter_critical_section();
    printf("# Traps information\n");
    for (int i = 0; i < YJKERNEL_ARCH_TRAP_COUNT; i++) {
        if (s_traps[i].callback != NULL) {
            printf("+ Trap %d\n", i);
            printf("|-+ Callback %08lx]\n", (unsigned long)s_traps[i].callback);
        }
    }
    leave_critical_section();
}

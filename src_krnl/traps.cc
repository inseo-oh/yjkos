// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include <kernel/hal.hh>
#include <kernel/mem/vmm.hh>
#include <kernel/result.hh>
#include <kernel/traps.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.hh>
#include <toolbox/base.hh>

struct TRAP_ENTRY {
    krnl::TRAP_CALLBACK *callback;

    krnl::RESULT register_handler(krnl::TRAP_CALLBACK *callback) {
        if (this->callback != NULL || callback == NULL) {
            return krnl::RESULT_ERR_INVALID_ARG;
        }
        this->callback = callback;
        return krnl::RESULT_OK;
    }

    void dispatch(int trap_num, krnl::hal::TRAP_FRAME *frame) const {
        if (this->callback != NULL) {
            this->callback(trap_num, frame);
        }
    }

    void show(int trap_num) const {
        if (this->callback == NULL) {
            return;
        }
        tb_printf("+ Trap %d\n", trap_num);
        tb_printf("|-+ Callback %08lx]\n", (unsigned long)this->callback);
    }
};

static TRAP_ENTRY s_traps[YJKERNEL_ARCH_TRAP_COUNT];

krnl::RESULT krnl::traps_register_handler(int trap_num, krnl::TRAP_CALLBACK *callback) {
    enter_critical_section();
    tb_assert(trap_num < YJKERNEL_ARCH_TRAP_COUNT);
    TRAP_ENTRY *entry = &s_traps[trap_num];
    krnl::RESULT res = entry->register_handler(callback);
    leave_critical_section();
    return res;
}
extern "C" void krnl::traps_trap(int trap_num, krnl::hal::TRAP_FRAME *frame) {
    s_traps[trap_num].dispatch(trap_num, frame);
}
void krnl::traps_show(void) {
    enter_critical_section();
    tb_printf("# Traps information\n");
    for (int i = 0; i < YJKERNEL_ARCH_TRAP_COUNT; i++) {
        s_traps[i].show(i);
    }
    leave_critical_section();
}

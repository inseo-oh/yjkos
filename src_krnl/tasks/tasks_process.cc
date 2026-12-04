/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <kernel/hal.hh>
#include <kernel/kernel.hh>
#include <kernel/mem.hh>
#include <kernel/lib/new.hh>
#include <kernel/tasks.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox.hh>

#define user_mode_addr_start() ((void *)0x80000000)
#define user_mode_addr_end() hal_kernel_space_base()

RESULT process_create(PROCESS **process_out, bool is_user) {
    RESULT res;

    VMM_ADDRSPACE *addrspace = NULL;
    PROCESS *process = NULL;
    if (is_user) {
        res = vmm_create_addrspace(
            &addrspace,
            user_mode_addr_start(),
            (long)((uintptr_t)user_mode_addr_end() - (uintptr_t)user_mode_addr_start()),
            true);
        if (res != RESULT_OK) {
            goto out;
        }
    } else {
        addrspace = vmm_kernel_addrspace();
    }
    process = new (NOTHROW) PROCESS;
    if (process == NULL) {
        res = RESULT_ERR_NOT_ENOUGH_MEMORY;
        goto out;
    }
    process->addrspace = addrspace;
    process->ref_count = 1;
    res = RESULT_OK;
    goto out;
out:
    if (res != RESULT_OK) {
        if (is_user) {
            vmm_delete_addrspace(addrspace);
        }
        delete process;
        process = NULL;
    } else {
        *process_out = process;
    }
    return res;
}
PROCESS *process_ref(PROCESS *self) {
    if (self == NULL) {
        return NULL;
    }
    self->ref_count++;
    return self;
}
void process_unref(PROCESS *self) {
    if (self == NULL) {
        return;
    }
    self->ref_count--;
    if (0 < self->ref_count) {
        return;
    }
    if (self->addrspace != vmm_kernel_addrspace()) {
        vmm_delete_addrspace(self->addrspace);
    }
    delete self;
}

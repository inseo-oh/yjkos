/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <new.hh>
#include <kernel/hal.hh>
#include <kernel/result.hh>
#include <kernel/mem/vmm.hh>
#include <kernel/tasks/process.hh>
#include <stddef.h>
#include <stdint.h>

static inline void *user_mode_addr_start() {
    return (void *)0x80000000;
}

static inline void *user_mode_addr_end() {
    return krnl::hal::mmu_kernel_space_base();
}

krnl::RESULT krnl::process::create(PROCESS **process_out, bool is_user) {
    krnl::RESULT res;

    krnl::VMM_ADDRSPACE *addrspace = NULL;
    PROCESS *process = NULL;
    if (is_user) {
        res = krnl::vmm::create_addrspace(
            &addrspace,
            user_mode_addr_start(),
            (long)((uintptr_t)user_mode_addr_end() - (uintptr_t)user_mode_addr_start()),
            true);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
    } else {
        addrspace = krnl::vmm::kernel_addrspace();
    }
    process = new (NOTHROW) PROCESS;
    if (process == NULL) {
        res = krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
        goto out;
    }
    process->addrspace = addrspace;
    process->ref_count = 1;
    res = krnl::RESULT_OK;
    goto out;
out:
    if (res != krnl::RESULT_OK) {
        if (is_user) {
            krnl::vmm::delete_addrspace(addrspace);
        }
        delete process;
        process = NULL;
    } else {
        *process_out = process;
    }
    return res;
}
PROCESS *krnl::process::ref(PROCESS *self) {
    if (self == NULL) {
        return NULL;
    }
    self->ref_count++;
    return self;
}
void krnl::process::unref(PROCESS *self) {
    if (self == NULL) {
        return;
    }
    self->ref_count--;
    if (0 < self->ref_count) {
        return;
    }
    if (self->addrspace != krnl::vmm::kernel_addrspace()) {
        krnl::vmm::delete_addrspace(self->addrspace);
    }
    delete self;
}

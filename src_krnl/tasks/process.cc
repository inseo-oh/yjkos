/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <kernel/hal.hh>
#include <kernel/mem/vmm.hh>
#include <kernel/result.hh>
#include <kernel/tasks/process.hh>
#include <new.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.hh>

static inline void *user_mode_addr_start() {
    return (void *)0x80000000;
}

static inline void *user_mode_addr_end() {
    return krnl::hal::mmu_kernel_space_base();
}

krnl::RESULT krnl::PROCESS::create(krnl::PROCESS **process_out, bool is_user) {
    krnl::RESULT res;

    krnl::VMM_ADDRSPACE *addrspace = NULL;
    krnl::PROCESS *process = NULL;
    if (is_user) {
        res = krnl::VMM_ADDRSPACE::create(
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
    process = new (NOTHROW) krnl::PROCESS(*addrspace, 0);
    if (process == NULL) {
        res = krnl::RESULT_ERR_NOT_ENOUGH_MEM;
        goto out;
    }
    res = krnl::RESULT_OK;
    goto out;
out:
    if (res != krnl::RESULT_OK) {
        if (process != NULL) {
            delete process;
        } else if (is_user) {
            delete addrspace;
        }
        process = NULL;
    } else {
        *process_out = process;
    }
    return res;
}
krnl::PROCESS::~PROCESS() {
    if (this->addrspace != NULL && this->addrspace->is_user) {
        delete this->addrspace;
    }
}
krnl::PROCESS *krnl::PROCESS::acquire_ref(void) {
    enter_critical_section();
    this->ref_count++;
    leave_critical_section();
    return this;
}
void krnl::PROCESS::release_ref(void) {
    enter_critical_section();
    tb_assert(0 < this->ref_count);
    this->ref_count--;
    bool destroy = this->ref_count == 0;
    leave_critical_section();
    if (destroy) {
        delete this;
    }
}

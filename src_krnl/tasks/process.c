// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include <kernel/hal.h>
#include <kernel/mem/vmm.h>
#include <kernel/result.h>
#include <kernel/tasks/process.h>
#include <toolbox/heap.h>
#include <stdint.h>
#include <toolbox/assert.h>

static void *user_mode_addr_start(void) { return (void *)0x80000000; }
static void *user_mode_addr_end(void) { return hal_mmu_kernel_space_base(); }

RESULT process_create(PROCESS **process_out, bool is_user) {
    RESULT res;
    VMM_ADDRSPACE *addrspace = NULL;
    PROCESS *process = NULL;
    if (is_user) {
        res = vmm_addrspace_create(&addrspace, user_mode_addr_start(),
            (long)((uintptr_t)user_mode_addr_end() - (uintptr_t)user_mode_addr_start()), true);
        if (res != RESULT_OK) goto out;
    } else {
        addrspace = vmm_kernel_addrspace();
    }
    process = heap_malloc(sizeof(PROCESS));
    if (process == NULL) {
        res = RESULT_ERR_NOT_ENOUGH_MEM;
        goto out;
    }
    process->addrspace = addrspace;
    process->priority = 0;
    process->ref_count = 1;
    res = RESULT_OK;
out:
    if (res != RESULT_OK) {
        if (process != NULL) heap_free(process);
        if (is_user && addrspace != NULL) vmm_addrspace_destroy(addrspace);
    } else {
        *process_out = process;
    }
    return res;
}
void process_destroy(PROCESS *self) {
    if (self->addrspace != NULL && self->addrspace->is_user) vmm_addrspace_destroy(self->addrspace);
    heap_free(self);
}
PROCESS *process_acquire_ref(PROCESS *self) {
    enter_critical_section();
    self->ref_count++;
    leave_critical_section();
    return self;
}
void process_release_ref(PROCESS *self) {
    enter_critical_section();
    assert(self->ref_count > 0);
    self->ref_count--;
    bool destroy = self->ref_count == 0;
    leave_critical_section();
    if (destroy) process_destroy(self);
}
long process_get_ref_count(PROCESS const *self) { return self->ref_count; }

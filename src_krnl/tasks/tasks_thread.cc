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

/*
 * Those init_ parameters are only valid for initial setup.
 * This of course applies to any new thread, but the boot thread is exception: It's thread for already running code.
 */
RESULT thread_create(THREAD **thread_out, PROCESS *process, long init_stack_size, void (*init_mainfunc)(void *), void *init_data) {
    RESULT res;
    VMM_ADDRSPACE *addrspace = process->addrspace;
    bool is_user = addrspace->is_user;
    tb_assert(!is_user || (is_user && 0 < init_stack_size));
    VMM_OBJECT *stack_object = NULL;
    THREAD *thread = NULL;
    void *stack_base = NULL;
    HAL_THREAD *hal_thread = NULL;
    if (0 < init_stack_size) {
        res = vmm_alloc(&stack_object, addrspace, init_stack_size, VMM_MAP_FLAG_WRITE);
        if (res != RESULT_OK) {
            goto out;
        }
        stack_base = stack_object->base;
    }
    res = hal_thread_create(&hal_thread, static_cast<uint32_t *>(stack_base), init_stack_size, init_mainfunc, init_data, process->addrspace->is_user);
    if (res != RESULT_OK) {
        goto out;
    }
    thread = new (NOTHROW) THREAD;
    if (thread == NULL) {
        res = RESULT_ERR_NOT_ENOUGH_MEMORY;
        goto out;
    }
    thread->hal_thread = hal_thread;
    thread->stack_object = stack_object;
    thread->process = process;
    res = RESULT_OK;
    goto out;
out:
    if (res != RESULT_OK) {
        vmm_free(stack_object);
        hal_thread_delete(hal_thread);
        delete thread;
        thread = NULL;
    } else {
        *thread_out = thread;
    }
    return res;
}
void thread_delete(THREAD *self) {
    if (self == NULL) {
        return;
    }
    enter_critical_section();
    vmm_free(self->stack_object);
    hal_thread_delete(self->hal_thread);
    delete self;
    leave_critical_section();
}
void thread_switch(THREAD *from, THREAD *to) {
    enter_critical_section();
    if (vmm_current_user_addrspace() != to->process->addrspace) {
        vmm_switch_to_user_addrspace(to->process->addrspace);
    }
    hal_thread_switch(from->hal_thread, to->hal_thread);
    leave_critical_section();
}

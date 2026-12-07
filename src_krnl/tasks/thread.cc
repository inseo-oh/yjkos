/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <kernel/hal.hh>
#include <kernel/mem/vmm.hh>
#include <kernel/result.hh>
#include <kernel/tasks/mutex.hh>
#include <kernel/tasks/process.hh>
#include <kernel/tasks/thread.hh>
#include <new.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.hh>
#include <toolbox/base.hh>

/*
 * Those init_ parameters are only valid for initial setup.
 * This of course applies to any new thread, but the boot thread is exception: It's thread for already running code.
 */
krnl::RESULT krnl::thread::create(THREAD **thread_out, PROCESS *process, long init_stack_size, void (*init_mainfunc)(void *), void *init_data) {
    krnl::RESULT res;
    krnl::VMM_ADDRSPACE *addrspace = process->addrspace;
    bool is_user = addrspace->is_user;
    tb_assert(!is_user || (is_user && 0 < init_stack_size));
    krnl::VMM_OBJECT *stack_object = NULL;
    THREAD *thread = NULL;
    void *stack_base = NULL;
    krnl::hal::THREAD *hal_thread = NULL;
    if (0 < init_stack_size) {
        res = krnl::vmm::alloc(&stack_object, addrspace, init_stack_size, krnl::VMM_MAP_FLAG_WRITE);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        stack_base = stack_object->base;
    }
    res = krnl::hal::thread_create(&hal_thread, static_cast<uint32_t *>(stack_base), init_stack_size, init_mainfunc, init_data, process->addrspace->is_user);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    thread = new (NOTHROW) THREAD;
    if (thread == NULL) {
        res = krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
        goto out;
    }
    thread->hal_thread = hal_thread;
    thread->stack_object = stack_object;
    thread->process = process;
    res = krnl::RESULT_OK;
    goto out;
out:
    if (res != krnl::RESULT_OK) {
        krnl::vmm::free(stack_object);
        krnl::hal::thread_destroy(hal_thread);
        delete thread;
        thread = NULL;
    } else {
        *thread_out = thread;
    }
    return res;
}
void krnl::thread::destroy(THREAD *self) {
    if (self == NULL) {
        return;
    }
    enter_critical_section();
    krnl::vmm::free(self->stack_object);
    krnl::hal::thread_destroy(self->hal_thread);
    delete self;
    leave_critical_section();
}
void krnl::thread::switch_to(THREAD *from, THREAD *to) {
    enter_critical_section();
    if (krnl::vmm::current_user_addrspace() != to->process->addrspace) {
        krnl::vmm::switch_to_user_addrspace(to->process->addrspace);
    }
    krnl::hal::thread_switch_to(from->hal_thread, to->hal_thread);
    leave_critical_section();
}

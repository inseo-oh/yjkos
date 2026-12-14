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
krnl::RESULT krnl::THREAD::create(THREAD **thread_out, krnl::PROCESS &process, long init_stack_size, void (*init_mainfunc)(void *), void *init_data) {
    krnl::RESULT res;
    krnl::VMM_ADDRSPACE *addrspace = process.addrspace;
    bool is_user = addrspace->is_user;
    tb_assert(!is_user || (is_user && 0 < init_stack_size));
    krnl::VMM_OBJECT *stack_object = NULL;
    THREAD *thread = NULL;
    void *stack_base = NULL;
    krnl::hal::THREAD *hal_thread = NULL;
    if (0 < init_stack_size) {
        res = addrspace->alloc(&stack_object, init_stack_size, krnl::VMM_MAP_FLAG_WRITE);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        stack_base = stack_object->base;
    }
    res = krnl::hal::thread_create(&hal_thread, static_cast<uint32_t *>(stack_base), init_stack_size, init_mainfunc, init_data, process.addrspace->is_user);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    thread = new (NOTHROW) THREAD;
    if (thread == NULL) {
        res = krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
        goto out;
    }
    thread->hal_thread = hal_thread;
    hal_thread = NULL;
    thread->stack_object = stack_object;
    stack_object = NULL;
    thread->process = process.ref();
    res = krnl::RESULT_OK;
    goto out;
out:
    if (res != krnl::RESULT_OK) {
        delete thread;
        if (stack_object != NULL) {
            stack_object->release();
        }
        krnl::hal::thread_destroy(hal_thread);
        thread = NULL;
    } else {
        *thread_out = thread;
    }
    return res;
}
krnl::THREAD::~THREAD() {
    enter_critical_section();
    if (this->stack_object != NULL) {
        this->stack_object->release();
    }
    krnl::hal::thread_destroy(this->hal_thread);
    if (this->process != NULL) {
        this->process->unref();
    }
    leave_critical_section();
}
void krnl::THREAD::switch_to(THREAD &to) {
    enter_critical_section();
    if (krnl::vmm::current_user_addrspace() != to.process->addrspace) {
        krnl::vmm::switch_to_user_addrspace(*to.process->addrspace);
    }
    krnl::hal::thread_switch_to(*this->hal_thread, *to.hal_thread);
    leave_critical_section();
}

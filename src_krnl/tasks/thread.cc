// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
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

// Those init_ parameters are only valid for initial setup.
// This of course applies to any new thread, but the boot thread is exception: It's thread for already running code.
krnl::RESULT krnl::THREAD::create(THREAD **thread_out, krnl::PROCESS &process, long init_stack_size, void (*entry_func)(void *), void *entry_data) {
    krnl::RESULT res;
    krnl::vmm::ADDRSPACE *addrspace = process.addrspace;
    bool is_user = addrspace->is_user;
    tb_assert(!is_user || (is_user && 0 < init_stack_size));
    krnl::vmm::OBJ *stack_obj = NULL;
    THREAD *thread = NULL;
    void *stack_base = NULL;
    krnl::hal::THREAD *hal_thread = NULL;
    krnl::vmm::ADDRSPACE *old_addrspace = krnl::vmm::current_user_addrspace();
    bool switched_addrspace = false;
    if (0 < init_stack_size) {
        res = addrspace->alloc(&stack_obj, init_stack_size, krnl::VMM_MAP_FLAG_WRITE);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        stack_base = stack_obj->virt_base;
        if (is_user && old_addrspace != addrspace) {
            krnl::vmm::switch_to_user_addrspace(*addrspace);
            switched_addrspace = true;
        }
    }
    res = krnl::hal::thread_create(&hal_thread, static_cast<uint32_t *>(stack_base), init_stack_size, entry_func, entry_data, process.addrspace->is_user);
    if (switched_addrspace) {
        if (old_addrspace != NULL) {
            krnl::vmm::switch_to_user_addrspace(*old_addrspace);
        }
    }
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    thread = new (NOTHROW) THREAD;
    if (thread == NULL) {
        res = krnl::RESULT_ERR_NOT_ENOUGH_MEM;
        goto out;
    }
    thread->hal_thread = hal_thread;
    hal_thread = NULL;
    thread->stack_obj = stack_obj;
    stack_obj = NULL;
    thread->process = process.acquire_ref();
    res = krnl::RESULT_OK;
    goto out;
out:
    if (res != krnl::RESULT_OK) {
        delete thread;
        if (stack_obj != NULL) {
            stack_obj->release();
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
    if (this->stack_obj != NULL) {
        this->stack_obj->release();
    }
    krnl::hal::thread_destroy(this->hal_thread);
    if (this->process != NULL) {
        this->process->release_ref();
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

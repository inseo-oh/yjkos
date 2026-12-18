// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include <kernel/hal.h>
#include <kernel/mem/vmm.h>
#include <kernel/result.h>
#include <kernel/tasks/process.h>
#include <kernel/tasks/thread.h>
#include <toolbox/heap.h>
#include <stdint.h>
#include <toolbox/assert.h>

RESULT thread_create(THREAD **thread_out, PROCESS *process, long init_stack_size, void (*entry_func)(void *), void *entry_data) {
    RESULT res;
    VMM_ADDRSPACE *addrspace = process->addrspace;
    bool is_user = addrspace->is_user;
    assert(!is_user || init_stack_size > 0);
    VMM_OBJ *stack_obj = NULL;
    THREAD *thread = NULL;
    void *stack_base = NULL;
    HAL_THREAD *hal_thread = NULL;
    VMM_ADDRSPACE *old_addrspace = vmm_current_user_addrspace();
    bool switched_addrspace = false;
    if (init_stack_size > 0) {
        res = vmm_addrspace_alloc(addrspace, &stack_obj, init_stack_size, VMM_MAP_FLAG_WRITE);
        if (res != RESULT_OK) goto out;
        stack_base = stack_obj->virt_base;
        if (is_user && old_addrspace != addrspace) {
            vmm_switch_to_user_addrspace(addrspace);
            switched_addrspace = true;
        }
    }
    res = hal_thread_create(&hal_thread, (uint32_t *)stack_base, init_stack_size, entry_func, entry_data, is_user);
    if (switched_addrspace && old_addrspace != NULL) vmm_switch_to_user_addrspace(old_addrspace);
    if (res != RESULT_OK) goto out;
    thread = heap_malloc(sizeof(THREAD));
    if (thread == NULL) {
        res = RESULT_ERR_NOT_ENOUGH_MEM;
        goto out;
    }
    thread->hal_thread = hal_thread;
    thread->process = process_acquire_ref(process);
    thread->waiting_mutex = NULL;
    thread->wait_lock_loc = (SRC_LOC){0};
    thread->stack_obj = stack_obj;
    thread->shutdown = false;
    hal_thread = NULL;
    stack_obj = NULL;
    res = RESULT_OK;
out:
    if (res != RESULT_OK) {
        if (thread != NULL) heap_free(thread);
        if (stack_obj != NULL) vmm_obj_release(stack_obj);
        hal_thread_destroy(hal_thread);
    } else {
        *thread_out = thread;
    }
    return res;
}
void thread_destroy(THREAD *self) {
    enter_critical_section();
    if (self->stack_obj != NULL) vmm_obj_release(self->stack_obj);
    hal_thread_destroy(self->hal_thread);
    if (self->process != NULL) process_release_ref(self->process);
    leave_critical_section();
    heap_free(self);
}
void thread_switch_to(THREAD *self, THREAD *to) {
    enter_critical_section();
    if (vmm_current_user_addrspace() != to->process->addrspace) vmm_switch_to_user_addrspace(to->process->addrspace);
    hal_thread_switch_to(self->hal_thread, to->hal_thread);
    leave_critical_section();
}

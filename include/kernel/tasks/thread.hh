/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef INCLUDE_KERNEL_TASKS_THREAD_HH__
#define INCLUDE_KERNEL_TASKS_THREAD_HH__
#include <kernel/hal.hh>
#include <kernel/mem/vmm.hh>
#include <kernel/result.hh>
#include <kernel/tasks/mutex.hh>
#include <kernel/tasks/process.hh>
#include <stddef.h>
#include <toolbox/srcloc.hh>

namespace krnl {

struct THREAD {
    krnl::hal::THREAD *hal_thread;
    krnl::PROCESS *process;
    krnl::MUTEX *waiting_mutex;
    tb::SRC_LOC wait_lock_loc;
    VMM_OBJ *stack_obj;
    bool shutdown;

    THREAD()
        : hal_thread(NULL), process(NULL), waiting_mutex(NULL), stack_obj(NULL), shutdown(false) {
        this->wait_lock_loc.file_name = NULL;
        this->wait_lock_loc.func_name = NULL;
        this->wait_lock_loc.line = 0;
    }

    static krnl::RESULT create(THREAD **thread_out, krnl::PROCESS &process, long init_stack_size, void (*entry_func)(void *), void *entry_data);

    ~THREAD();

    void switch_to(THREAD &to);
};

} // namespace krnl
#endif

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

/** Represents a schedulable thread and its kernel-managed state. */
struct THREAD {
    krnl::hal::THREAD *hal_thread;                  /**< Hardware-specific thread state. */
    krnl::PROCESS *process;                         /**< Owning reference to the associated process. */
    krnl::MUTEX *waiting_mutex;                     /**< Non-owning reference to the mutex this thread is waiting to acquire. */
    tb::SOURCE_LOCATION waiting_mutex_requested_by; /**< Source location of the pending mutex lock request. */
    VMM_OBJECT *stack_object;                       /**< Virtual memory object used for the thread stack, or NULL. */
    bool shutdown;                                  /**< Whether the scheduler should shut down this thread. */

    /** Initializes the thread state to inactive defaults. */
    THREAD()
        : hal_thread(NULL), process(NULL), waiting_mutex(NULL), stack_object(NULL), shutdown(false) {
        this->waiting_mutex_requested_by.file_name = NULL;
        this->waiting_mutex_requested_by.func_name = NULL;
        this->waiting_mutex_requested_by.line = 0;
    }

    /**
     * Creates a thread in a process.
     * @param thread_out Output parameter that receives the new thread.
     *                   The value is undefined if the operation fails.
     * @param process Process that owns the thread. The new thread retains a reference to it.
     * @param init_stack_size Stack size in bytes. Use zero to use the kernel stack.
     *                        User threads require a nonzero stack size.
     * @param init_mainfunc Thread entry function. Pass NULL for the already-running initial thread.
     * @param init_data Value passed to `init_mainfunc` when the thread starts.
     * @return krnl::RESULT_OK on success; otherwise, an error code.
     */
    static krnl::RESULT create(THREAD **thread_out, krnl::PROCESS &process, long init_stack_size, void (*init_mainfunc)(void *), void *init_data);

    /** Releases this thread's process reference, stack, and hardware state in a critical section. */
    ~THREAD();

    /**
     * Switches execution from this thread to `to`.
     * @param to Thread to switch to.
     */
    void switch_to(THREAD &to);
};

} // namespace krnl
#endif

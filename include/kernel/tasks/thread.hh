/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef INCLUDE_KERNEL_TASKS_THREAD_HH__
#define INCLUDE_KERNEL_TASKS_THREAD_HH__
#include <kernel/hal.hh>
#include <kernel/mem/vmm.hh>
#include <kernel/tasks/mutex.hh>
#include <kernel/tasks/process.hh>
#include <toolbox/base.hh>

namespace krnl {

/** Represents a schedulable thread and its kernel-managed state. */
typedef struct {
    krnl::hal::THREAD *hal_thread;                  /**< Hardware-specific thread state. */
    PROCESS *process;                               /**< Non-owning reference to the associated process. */
    MUTEX *waiting_mutex;                           /**< Non-owning reference to the mutex this thread is waiting to acquire. */
    tb::SOURCE_LOCATION waiting_mutex_requested_by; /**< Source location of the pending mutex lock request. */
    VMM_OBJECT *stack_object;                       /**< Virtual memory object used for the thread stack, or NULL. */
    bool shutdown;                                  /**< Whether the scheduler should shut down this thread. */
} THREAD;

namespace thread {

/**
 * Creates a thread in a process.
 * @param thread_out Output parameter that receives the new thread.
 *                   The value is undefined if the operation fails.
 * @param process Process that owns the thread.
 * @param init_stack_size Stack size in bytes. Use zero to use the kernel stack.
 *                        User threads require a nonzero stack size.
 * @param init_mainfunc Thread entry function. Pass NULL for the already-running initial thread.
 * @param init_data Value passed to `init_mainfunc` when the thread starts.
 * @return krnl::RESULT_OK on success; otherwise, an error code.
 */
krnl::RESULT create(THREAD **thread_out, PROCESS *process, long init_stack_size, void (*init_mainfunc)(void *), void *init_data);

/**
 * Deletes a thread and releases its stack and hardware-specific state. A NULL pointer is ignored.
 * @param self Thread to delete.
 */
void destroy(THREAD *self);

/**
 * Switches execution from one thread to another.
 * @param from Thread to switch from.
 * @param to Thread to switch to.
 */
void switch_to(THREAD *from, THREAD *to);

} // namespace thread

} // namespace krnl
#endif

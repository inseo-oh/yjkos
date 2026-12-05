/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

/** @file */
#ifndef YJKERNEL_KERNEL_TASKS_H__
#define YJKERNEL_KERNEL_TASKS_H__
#include <kernel/hal.hh>
#include <kernel/kernel.hh>
#include <kernel/mem.hh>
#include <stdbool.h>
#include <toolbox.hh>

/* mutex **********************************************************************/

/**
 * Mutex that protects a shared resource.
 * @note Initialize the mutex to zero before use.
 */
typedef struct {
    bool locked;                    /**< Whether the mutex is locked. */
    TB_SOURCE_LOCATION lock_source; /**< Source location that most recently acquired the mutex. */
} MUTEX;

/**
 * Attempts to acquire a mutex without waiting.
 * @param self Mutex to acquire.
 * @param loc Source location of the lock attempt.
 * @return true if this call acquired the mutex; false if it was already locked.
 */
bool __mutex_try_lock(MUTEX *self, TB_SOURCE_LOCATION loc);

/**
 * Acquires a mutex, suspending the current thread until the mutex is available.
 * @param self Mutex to acquire.
 * @param loc Source location of the lock attempt.
 */
void __mutex_lock(MUTEX *self, TB_SOURCE_LOCATION loc);

/**
 * Releases a mutex.
 * @param self Mutex to release.
 */
void mutex_unlock(MUTEX *self);

/**
 * Attempts to acquire `self` without waiting and records the call site.
 * @return true if this call acquired the mutex; false if it was already locked.
 */
#define mutex_try_lock(self) __mutex_try_lock(self, tb_source_location())

/** Acquires `self`, waiting until it becomes available, and records the call site. */
#define mutex_lock(self) __mutex_lock(self, tb_source_location())

/* process ********************************************************************/

/**
 * A process groups threads that share an address space and scheduling priority.
 * Processes use reference counting; the process is destroyed when its reference count reaches zero.
 */
typedef struct {
    VMM_ADDRSPACE *addrspace; /**< Address space owned by a user process, or a non-owning reference to the kernel address space. */
    long priority;            /**< Scheduling priority. Lower values indicate higher priority. */
    long ref_count;           /**< Number of references to the process. */
} PROCESS;

/**
 * Creates a process with an address space.
 * @param process_out Output parameter that receives the new process.
 *                    The value is undefined if the operation fails.
 * @param is_user Whether to create a user process. Kernel processes use the shared kernel address space.
 * @return RESULT_OK on success; otherwise, an error code.
 */
namespace krnl { namespace process {
RESULT create(PROCESS **process_out, bool is_user);
}}
/**
 * Increments a process's reference count.
 * @param self Process to reference. A NULL pointer is ignored.
 * @return `self`, or NULL if `self` is NULL.
 */
namespace krnl { namespace process {
PROCESS *ref(PROCESS *self);
}}
/**
 * Decrements a process's reference count and destroys it when the count reaches zero.
 * @param self Process to release. A NULL pointer is ignored.
 */
namespace krnl { namespace process {
void unref(PROCESS *self);
}}

/* thread *********************************************************************/

/** Represents a schedulable thread and its kernel-managed state. */
typedef struct {
    HAL_THREAD *hal_thread;                        /**< Hardware-specific thread state. */
    PROCESS *process;                              /**< Non-owning reference to the associated process. */
    MUTEX *waiting_mutex;                          /**< Non-owning reference to the mutex this thread is waiting to acquire. */
    TB_SOURCE_LOCATION waiting_mutex_requested_by; /**< Source location of the pending mutex lock request. */
    VMM_OBJECT *stack_object;                      /**< Virtual memory object used for the thread stack, or NULL. */
    bool shutdown;                                 /**< Whether the scheduler should shut down this thread. */
} THREAD;

/**
 * Creates a thread in a process.
 * @param thread_out Output parameter that receives the new thread.
 *                   The value is undefined if the operation fails.
 * @param process Process that owns the thread.
 * @param init_stack_size Stack size in bytes. Use zero to use the kernel stack.
 *                        User threads require a nonzero stack size.
 * @param init_mainfunc Thread entry function. Pass NULL for the already-running initial thread.
 * @param init_data Value passed to `init_mainfunc` when the thread starts.
 * @return RESULT_OK on success; otherwise, an error code.
 */
namespace krnl { namespace thread {
RESULT create(THREAD **thread_out, PROCESS *process, long init_stack_size, void (*init_mainfunc)(void *), void *init_data);
}}

/**
 * Deletes a thread and releases its stack and hardware-specific state. A NULL pointer is ignored.
 * @param self Thread to delete.
 */
namespace krnl { namespace thread {
void destroy(THREAD *self);
}}

/**
 * Switches execution from one thread to another.
 * @param from Thread to switch from.
 * @param to Thread to switch to.
 */
namespace krnl { namespace thread {
void switch_to(THREAD *from, THREAD *to);
}}

/* sched **********************************************************************/
/**
 * Blocks the current thread until it can acquire a mutex.
 * @param mutex Mutex the current thread is waiting to acquire.
 * @param lock_source Source location of the lock request.
 */
namespace krnl { namespace sched {
void wait_mutex(MUTEX *mutex, TB_SOURCE_LOCATION const *lock_source);
}}

/**
 * Adds a thread to the scheduler queue for its process priority.
 * @param thread Thread to queue.
 */
namespace krnl { namespace sched {
void queue(THREAD *thread);
}}

/** Selects and switches to the next runnable thread, if one is available. */
namespace krnl { namespace sched {
void schedule(void);
}}
/** Initializes the scheduler's initial kernel process and running thread. */
namespace krnl { namespace sched {
void init_initial_process(void);
}}
/** Displays scheduler queues, processes, and threads. */
namespace krnl { namespace sched {
void show(void);
}}

#endif

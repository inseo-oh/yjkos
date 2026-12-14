/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef INCLUDE_KERNEL_TASKS_SCHED_HH__
#define INCLUDE_KERNEL_TASKS_SCHED_HH__
#include <kernel/tasks/mutex.hh>
#include <kernel/tasks/thread.hh>
#include <toolbox/srcloc.hh>

namespace krnl {

namespace sched {

/**
 * Blocks the current thread until it can acquire a mutex.
 * @param mutex Mutex the current thread is waiting to acquire.
 * @param lock_source Source location of the lock request.
 */
void wait_mutex(krnl::MUTEX &mutex, tb::SOURCE_LOCATION const &lock_source);

/**
 * Adds a thread to the scheduler queue for its process priority.
 * @param thread Thread to queue.
 */
void queue(THREAD *thread);

/** Selects and switches to the next runnable thread, if one is available. */
void schedule(void);
/** Initializes the scheduler's initial kernel process and running thread. */
void init_initial_process(void);
/** Displays scheduler queues, processes, and threads. */
void show(void);

} // namespace sched

} // namespace krnl
#endif

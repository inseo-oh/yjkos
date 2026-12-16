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

void wait_mutex(krnl::MUTEX &mutex, tb::SRC_LOC const &lock_loc);

void enqueue_thread(THREAD *thread);

void schedule(void);
void init_initial_process(void);
void show(void);

} // namespace sched

} // namespace krnl
#endif

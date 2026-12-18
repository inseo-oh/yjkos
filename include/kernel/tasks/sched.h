// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once
#include <kernel/tasks/mutex.h>
#include <kernel/tasks/thread.h>
#include <toolbox/srcloc.h>

void sched_wait_mutex(MUTEX *mutex, SRC_LOC const *lock_loc);
void sched_enqueue_thread(THREAD *thread);
void sched_schedule(void);
void sched_init_initial_process(void);
void sched_show(void);

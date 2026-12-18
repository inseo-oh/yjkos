// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once
#include <kernel/hal.h>
#include <kernel/mem/vmm.h>
#include <kernel/result.h>
#include <kernel/tasks/mutex.h>
#include <kernel/tasks/process.h>
#include <stddef.h>
#include <toolbox/srcloc.h>

typedef struct THREAD {
    HAL_THREAD *hal_thread;
    PROCESS *process;
    MUTEX *waiting_mutex;
    SRC_LOC wait_lock_loc;
    VMM_OBJ *stack_obj;
    bool shutdown;

} THREAD;
RESULT thread_create(THREAD **thread_out, PROCESS *process, long init_stack_size, void (*entry_func)(void *), void *entry_data);
void thread_destroy(THREAD *self);
void thread_switch_to(THREAD *self, THREAD *to);

/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef YJKERNEL_KERNEL_TASKS_H__
#define YJKERNEL_KERNEL_TASKS_H__
#include <kernel/hal.h>
#include <kernel/mem.h>
#include <stdbool.h>
#include <toolbox.h>

/* mutex **********************************************************************/
typedef struct {
    _Atomic bool locked;
    TB_SOURCE_LOCATION lock_source;
} MUTEX;

bool __mutex_try_lock(MUTEX *self, TB_SOURCE_LOCATION loc);
void __mutex_lock(MUTEX *self, TB_SOURCE_LOCATION loc);
void mutex_unlock(MUTEX *self);

#define mutex_try_lock(self) __mutex_try_lock(self, tb_source_location())
#define mutex_lock(self) __mutex_lock(self, tb_source_location())

/* process ********************************************************************/
typedef struct {
    VMM_ADDRSPACE *addrspace; /* Non-owning reference if it's kernel address space */
    long priority;
    long ref_count;
} PROCESS;

RESULT process_create(PROCESS **process_out, bool is_user);
PROCESS *process_ref(PROCESS *self);
void process_unref(PROCESS *self);

/* thread *********************************************************************/
typedef struct {
    HAL_THREAD *hal_thread;
    PROCESS *process;     /* Non-owning reference */
    MUTEX *waiting_mutex; /* Non-owning reference */
    TB_SOURCE_LOCATION waiting_mutex_requested_by;
    VMM_OBJECT *stack_object;
    bool shutdown;
} THREAD;

RESULT thread_create(THREAD **thread_out, PROCESS *process, long init_stack_size, void (*init_mainfunc)(void *), void *init_data);
void thread_delete(THREAD *self);
void thread_switch(THREAD *from, THREAD *to);

/* sched **********************************************************************/
void sched_wait_mutex(MUTEX *mutex, TB_SOURCE_LOCATION const *lock_source);
void sched_queue(THREAD *thread);
void sched_schedule(void);
void sched_init_initial_process(void);
void sched_show(void);

#endif
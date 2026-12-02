/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <kernel/hal.hh>
#include <kernel/kernel.hh>
#include <kernel/lib.hh>
#include <kernel/mem.hh>
#include <kernel/tasks.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox.hh>

/*
 * Each queue has associated priority, and when selecting the next thread we
 * start from lowest priority, but every time a queue is selected, remaining
 * opportunities is decreased.
 * (Initial opportunities count is 1 for lowest priority, 2 for next lowest,
 * and so on...)
 *
 * When opportunities become zero, that queue is no longer selected, thus lower
 * priority queues are selected less than higher priority ones.
 */

typedef struct {
    /* Lower value -> Higher priority (similar to UNIX niceness) */
    long priority;
    long opportunities;
    THREAD **threads; /* Non-owning reference */
    long threads_len;
} QUEUE;

/******************************************************************************/

#define KERNEL_PROCESS_PRIORITY 20

static QUEUE **s_queues;
static long s_queues_len;
static QUEUE *s_current_queue; /* Non-owning reference */
static THREAD *s_running_thread;
static THREAD **s_mutex_wait_threads; /* Non-owning reference */
static long s_mutex_wait_threads_len;
static PROCESS *s_kernel_process;
static bool s_first_queue_logged;

/* If insert_after is NULL, queue will be inserted at front. */
static RESULT alloc_queue(QUEUE **queue_out, QUEUE *insert_after, long priority) {
    RESULT res;
    enter_critical_section();
    long insert_idx = -1;
    for (long i = 0; i < s_queues_len; i++) {
        if (s_queues[i] == insert_after) {
            insert_idx = i + 1;
        }
    }
    tb_assert(insert_after == NULL || insert_idx != -1);
    QUEUE *queue = static_cast<QUEUE *>(kmalloc(sizeof(*queue)));
    if (queue == NULL) {
        res = RESULT_ERR_NOT_ENOUGH_MEMORY;
        goto out;
    }
    queue->priority = priority;

    QUEUE **new_queues;
    if (insert_after == NULL) {
        new_queues = static_cast<QUEUE **>(insert_into_arraylist(&queue, 0, s_queues, &s_queues_len));
    } else {
        new_queues = static_cast<QUEUE **>(insert_into_arraylist(&queue, insert_idx, s_queues, &s_queues_len));
    }
    if (new_queues == NULL) {
        res = RESULT_ERR_NOT_ENOUGH_MEMORY;
        goto out;
    }
    s_queues = new_queues;
    res = RESULT_OK;
out:
    if (res != RESULT_OK) {
        kfree(queue);
    } else {
        *queue_out = queue;
    }
    leave_critical_section();
    return res;
}
static RESULT get_queue(QUEUE **queue_out, long priority) {
    enter_critical_section();
    QUEUE *insert_after = NULL;
    QUEUE *result_queue = NULL;
    bool should_insert_front = false;
    QUEUE *queue = NULL;
    if (s_queues_len != 0) {
        queue = s_queues[0];
        if (priority < queue->priority) {
            should_insert_front = true;
        }
    }
    if (!should_insert_front) {
        for (long i = 0; i < s_queues_len; i++) {
            QUEUE *queue = s_queues[i];
            QUEUE *next_queue = NULL;
            if (i + 1 < s_queues_len) {
                next_queue = s_queues[i + 1];
            }
            /* Found the queue */
            if (queue->priority == priority) {
                result_queue = queue;
                break;
            }
            /* No more queue */
            if (next_queue == NULL) {
                insert_after = queue;
                break;
            }
            /* Given priority is between current and next queue's priority. */
            if ((queue->priority < priority) &&
                (priority < next_queue->priority)) {
                insert_after = queue;
                break;
            }
        }
    }
    RESULT res;
    if (result_queue != NULL) {
        *queue_out = result_queue;
        res = RESULT_OK;
    } else {
        res = alloc_queue(queue_out, insert_after, priority);
    }
    leave_critical_section();
    return res;
}
static void reset_queues(void) {
    /*
     * We have to reset the scheduler either because we are scheduling for
     * the first time, or every queue ran out of opportunities.
     */
    enter_critical_section();
    long opportunities = s_queues_len;
    for (long i = 0; i < s_queues_len; i++) {
        QUEUE *queue = s_queues[i];
        queue->opportunities = opportunities;
        opportunities--;
    }
    leave_critical_section();
}
static long find_next_queue_index(long start_index) {
    enter_critical_section();
    long count = s_queues_len;
    long res_idx = -1;
    for (long i = 0; i < count; i++) {
        long index = (start_index + i) % count;
        QUEUE const *queue = s_queues[index];
        if (queue->opportunities != 0 && 0 < queue->threads_len) {
            res_idx = index;
            break;
        }
    }
    leave_critical_section();
    return res_idx;
}
/* Returns NULL if there is no queue to switch to */
static QUEUE *pick_next_queue(void) {
    enter_critical_section();
    long curr_queue_index = -1;
    for (long i = 0; i < s_queues_len; i++) {
        if (s_queues[i] == s_current_queue) {
            curr_queue_index = i;
        }
    }
    long queues_len = s_queues_len;
    if (queues_len == 0) {
        leave_critical_section();
        return NULL;
    }
    long start_index = 0;
    if (0 <= curr_queue_index) {
        start_index = (curr_queue_index + 1) % queues_len;
    }
    long res_idx = find_next_queue_index(start_index);
    if (res_idx == -1) {
        reset_queues();
        res_idx = find_next_queue_index(start_index);
    }
    if (res_idx == -1) {
        leave_critical_section();
        return NULL;
    }
    QUEUE *queue = s_queues[res_idx];
    queue->opportunities--;
    s_current_queue = queue;
    leave_critical_section();
    return queue;
}
static THREAD *pick_next_task_from_mutex_wait_list(void) {
    enter_critical_section();
    THREAD *result = NULL;
    for (long i = 0; i < s_mutex_wait_threads_len; i++) {
        THREAD *thread = s_mutex_wait_threads[i];
        tb_assert(thread->waiting_mutex != NULL);
        if (__mutex_try_lock(thread->waiting_mutex, thread->waiting_mutex_requested_by)) {
            remove_from_arraylist(&s_mutex_wait_threads[i], s_mutex_wait_threads, &s_mutex_wait_threads_len);
            result = thread;
            if (result->shutdown) {
                mutex_unlock(thread->waiting_mutex);
            }
            thread->waiting_mutex = NULL;
            /* Since the list was mutated inside loop, we must get out of here */
            break;
        }
    }
    leave_critical_section();
    return result;
}
static THREAD *pick_next_task(void) {
    enter_critical_section();
    THREAD *result = NULL;
    while (1) {
        result = pick_next_task_from_mutex_wait_list();
        if (result == NULL) {
            while (1) {
                QUEUE *queue = pick_next_queue();
                if (queue == NULL) {
                    break;
                }
                THREAD *thread = queue->threads[queue->threads_len - 1];
                queue->threads_len--;
                if (thread == s_running_thread) {
                    continue;
                }
                if (thread == NULL) {
                    break;
                }
                result = thread;
                break;
            }
        }
        if ((result == NULL) || (!result->shutdown)) {
            break;
        }
        thread_delete(result);
        result = NULL;
    }
    leave_critical_section();
    return result;
}
void sched_wait_mutex(MUTEX *mutex, TB_SOURCE_LOCATION const *lock_source) {
    enter_critical_section();

    tb_assert(mutex->locked);
    tb_assert(s_running_thread != NULL);
    tb_memcpy(&s_running_thread->waiting_mutex_requested_by, lock_source, sizeof(*lock_source));
    tb_assert(s_running_thread->waiting_mutex == NULL);
    s_running_thread->waiting_mutex = mutex;

    THREAD *next_thread = pick_next_task();
    tb_assert(next_thread != NULL);
    THREAD *old_thread = s_running_thread;
    tb_assert(next_thread != old_thread);

    THREAD **new_mutex_wait_threads = static_cast<THREAD **>(insert_into_arraylist(&s_running_thread, 0, s_mutex_wait_threads, &s_mutex_wait_threads_len));
    tb_assert(new_mutex_wait_threads != NULL);
    s_mutex_wait_threads = new_mutex_wait_threads;
    s_running_thread = next_thread;
    thread_switch(old_thread, next_thread);

    leave_critical_section();
}
void sched_queue(THREAD *thread) {
    enter_critical_section();
    QUEUE *queue = NULL;
    RESULT res = get_queue(&queue, thread->process->priority);
    tb_assert(res == RESULT_OK);
    for (long i = 0; i < queue->threads_len; i++) {
        tb_assert(queue->threads[i] != thread);
    }
    THREAD **new_threads = static_cast<THREAD **>(insert_into_arraylist(&thread, 0, queue->threads, &queue->threads_len));
    tb_assert(new_threads != NULL);
    queue->threads = new_threads;
    if (!s_first_queue_logged) {
        tb_printf("sched_queue: first thread inserted; restoring interrupts.\n");
        s_first_queue_logged = true;
    }
    leave_critical_section();
}
void sched_schedule(void) {
    enter_critical_section();
    THREAD *next_thread = pick_next_task();
    THREAD *old_thread;
    if (next_thread == NULL) {
        goto out;
    }
    /*
     * Note that it is safe to call sched_schedule() before calling
     * sched_initbootthread(), as long as it's called before creating
     * any other threads.
     * If there are no other threads to switch, we will never reach here,
     * so it doesn't trip below assertion.
     */
    tb_assert(s_running_thread != NULL);
    sched_queue(s_running_thread);
    old_thread = s_running_thread;
    tb_assert(old_thread != NULL);
    tb_assert(next_thread != old_thread);
    s_running_thread = next_thread;
    thread_switch(old_thread, next_thread);
out:
    leave_critical_section();
}
void sched_init_initial_process(void) {
    tb_assert(s_running_thread == NULL);
    /*
     * Init values for thread is not used, as those are only used for fresh new
     * threads, and boot thread is what we are running now.
     */
    RESULT res = process_create(&s_kernel_process, false);
    tb_assert(res == RESULT_OK);
    res = thread_create(&s_running_thread, s_kernel_process, 0, NULL, NULL);
    tb_assert(res == RESULT_OK);
    s_running_thread->process->priority = KERNEL_PROCESS_PRIORITY;
}

static void show_process(PROCESS *process, THREAD **threads, long threads_len) {
    tb_printf(
        "|-+ Process %08lx [Addrspace %08lx, Priority %ld, RefCount %ld, Type %s]\n",
        (long)(uintptr_t)process,
        (long)(uintptr_t)process->addrspace,
        (long)(uintptr_t)process->priority,
        (long)(uintptr_t)process->ref_count,
        process->addrspace->is_user ? "USER" : "KERNEL");
    /* Show threads of this process */
    for (long i = 0; i < threads_len; i++) {
        THREAD *thread = threads[i];
        if (thread->process != process) {
            continue;
        }
        char const *status;
        if (thread->shutdown) {
            status = "SHUTDOWN";
        } else if (thread->waiting_mutex != NULL) {
            status = "MTX-WAIT";
        } else if (thread == s_running_thread) {
            status = "RUNNING";
        } else {
            status = "QUEUED";
        }
        tb_printf(
            "| |-- Thread %08lx [HALThread %08lx, StackObj %08lx, Status %s]\n",
            (long)(uintptr_t)thread,
            (long)(uintptr_t)thread->hal_thread,
            (long)(uintptr_t)thread->stack_object,
            status);
        if (thread->waiting_mutex != NULL) {
            tb_printf(
                "| |   > Mutex %08lx Lock requested by %s:%d (%s)\n",
                (long)(uintptr_t)thread->waiting_mutex,
                thread->waiting_mutex_requested_by.file_name,
                thread->waiting_mutex_requested_by.line,
                thread->waiting_mutex_requested_by.func_name);
        }
    }
}
void sched_show(void) {
    enter_critical_section();
    tb_printf("# Scheduler information\n\n");
    tb_printf("1. Scheduler queues\n");
    for (long i = 0; i < s_queues_len; i++) {
        QUEUE *queue = s_queues[i];
        tb_printf(
            "+ Queue %08lx [Opportunities %ld, Priority %ld, %ld Thread(s)]\n",
            (long)(uintptr_t)queue, queue->opportunities, queue->priority, queue->threads_len);
        /* Show processes using list of threads */
        for (long i = 0; i < queue->threads_len; i++) {
            PROCESS *process = queue->threads[i]->process;
            bool found_same = false;
            for (long j = 0; j < i; j++) {
                if (queue->threads[j]->process == process) {
                    found_same = true;
                    continue;
                }
            }
            if (found_same) {
                continue;
            }
            show_process(process, queue->threads, queue->threads_len);
        }
        if (i + 1 < s_queues_len) {
            tb_printf("| |\n");
        }
    }
    tb_printf("\n");
    tb_printf("2. Running process\n");
    show_process(s_running_thread->process, &s_running_thread, 1);
    tb_printf("\n");
    tb_printf("3. Processes containing mutex-wait threads\n");
    for (long i = 0; i < s_mutex_wait_threads_len; i++) {
        PROCESS *process = s_mutex_wait_threads[i]->process;
        show_process(process, s_mutex_wait_threads, s_mutex_wait_threads_len);
    }
    tb_printf("\n");
    leave_critical_section();
}

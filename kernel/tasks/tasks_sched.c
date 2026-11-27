/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <kernel/hal.h>
#include <kernel/kernel.h>
#include <kernel/lib.h>
#include <kernel/mem.h>
#include <kernel/tasks.h>
#include <stdint.h>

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

static QUEUE *s_queues;
static long s_queues_len;
static QUEUE *s_current_queue; /* Non-owning reference */
static THREAD *s_running_thread;
static THREAD **s_mutex_wait_threads; /* Non-owning reference */
static long s_mutex_wait_threads_len;
static PROCESS *s_kernel_process;

/* If insert_after is NULL, queue will be inserted at front. */
static RESULT alloc_queue(QUEUE **queue_out, QUEUE *insert_after, long priority) {
    RESULT res;
    enter_critical_section();
    long insert_idx = -1;
    for (long i = 0; i < s_queues_len; i++) {
        if (&s_queues[i] == insert_after) {
            insert_idx = i + 1;
        }
    }
    kassert(insert_after == NULL || insert_idx != -1);
    QUEUE *queue = kmalloc(sizeof(*queue));
    if (queue == NULL) {
        res = RESULT_ERR_NOT_ENOUGH_MEMORY;
        goto out;
    }
    queue->priority = priority;

    void *new_queues;
    if (insert_after == NULL) {
        new_queues = insert_into_arraylist(queue, 0, &s_queues, &s_queues_len);
    } else {
        new_queues = insert_into_arraylist(queue, insert_idx, &s_queues, &s_queues_len);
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
        queue = &s_queues[0];
        if (priority < queue->priority) {
            should_insert_front = true;
        }
    }
    if (!should_insert_front) {
        for (long i = 0; i < s_queues_len; i++) {
            QUEUE *queue = &s_queues[i];
            QUEUE *next_queue = NULL;
            if (i + 1 < s_queues_len) {
                next_queue = &s_queues[i + 1];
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
        QUEUE *queue = &s_queues[i];
        queue->opportunities = opportunities;
        opportunities--;
    }
    leave_critical_section();
}
/* current_queue_index may be -1 if there's no current queue */
static long find_next_queue_index(long start_index, long current_queue_index) {
    enter_critical_section();
    kassert(start_index != current_queue_index);
    long count = s_queues_len;
    long res_idx = -1;
    for (long i = 0; i < count; i++) {
        long index = (start_index + i) % count;
        if (current_queue_index == index) {
            res_idx = -1;
            break;
        }
        QUEUE const *queue = &s_queues[index];
        if (
            (queue->opportunities != 0 && !queue->threads_len)) {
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
        if (&s_queues[i] == s_current_queue) {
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
    long res_idx = find_next_queue_index(start_index, curr_queue_index);
    if (res_idx == -1) {
        reset_queues();
        res_idx = find_next_queue_index(start_index, curr_queue_index);
    }
    if (res_idx == -1) {
        leave_critical_section();
        return NULL;
    }
    QUEUE *queue = &s_queues[res_idx];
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
        kassert(thread->waiting_mutex != NULL);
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
            do {
                QUEUE *queue = pick_next_queue();
                if (queue == NULL) {
                    break;
                }
                THREAD *thread = queue->threads[queue->threads_len - 1];
                queue->threads_len--;
                if (thread == NULL) {
                    break;
                }
                result = thread;
            } while (0);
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
void sched_wait_mutex(MUTEX *mutex, SOURCE_LOCATION const *lock_source) {
    enter_critical_section();

    THREAD **new_mutex_wait_threads = insert_into_arraylist(s_running_thread, 0, s_mutex_wait_threads, &s_mutex_wait_threads_len);
    kassert(new_mutex_wait_threads != NULL);
    s_mutex_wait_threads = new_mutex_wait_threads;
    kassert(mutex->locked);
    kmemcpy(&s_running_thread->waiting_mutex_requested_by, lock_source, sizeof(*lock_source));
    THREAD *next_thread = pick_next_task();
    kassert(next_thread != NULL);
    kassert(s_running_thread != NULL);
    kassert(s_running_thread->waiting_mutex == NULL);
    s_running_thread->waiting_mutex = mutex;
    THREAD *old_thread = s_running_thread;
    kassert(next_thread != old_thread);
    s_running_thread = next_thread;
    thread_switch(old_thread, next_thread);

    leave_critical_section();
}
void sched_queue(THREAD *thread) {
    enter_critical_section();
    QUEUE *queue = NULL;
    RESULT res = get_queue(&queue, thread->process->priority);
    kassert(res == RESULT_OK);
    THREAD **new_threads = insert_into_arraylist(s_running_thread, 0, queue->threads, &queue->threads_len);
    kassert(new_threads != NULL);
    queue->threads = new_threads;
    leave_critical_section();
}
void sched_schedule(void) {
    enter_critical_section();
    THREAD *next_thread = pick_next_task();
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
    kassert(s_running_thread != NULL);
    sched_queue(s_running_thread);
    THREAD *old_thread = s_running_thread;
    kassert(old_thread != NULL);
    kassert(next_thread != old_thread);
    s_running_thread = next_thread;
    thread_switch(old_thread, next_thread);
out:
    leave_critical_section();
}
void sched_init_initial_process(void) {
    kassert(s_running_thread == NULL);
    /*
     * Init values for thread is not used, as those are only used for fresh new
     * threads, and boot thread is what we are running now.
     */
    RESULT res = process_create(&s_kernel_process, false);
    kassert(res == RESULT_OK);
    res = thread_create(&s_running_thread, s_kernel_process, 0, NULL, NULL);
    kassert(res == RESULT_OK);
    s_running_thread->process->priority = KERNEL_PROCESS_PRIORITY;
}

// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include <kernel/hal.h>
#include <kernel/mem/vmm.h>
#include <kernel/result.h>
#include <kernel/tasks/mutex.h>
#include <kernel/tasks/process.h>
#include <kernel/tasks/sched.h>
#include <kernel/tasks/thread.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <toolbox/assert.h>
#include <toolbox/base.h>
#include <toolbox/heap.h>
#include <vector.h>

typedef struct THREAD_VECTOR {
    THREAD **data;
    long len;
    long capacity;
} THREAD_VECTOR;
typedef struct QUEUE_VECTOR {
    struct PRIORITY_THREAD_QUEUE **data;
    long len;
    long capacity;
} QUEUE_VECTOR;

// Each queue has associated priority, and when selecting the next thread we
// start from lowest priority, but every time a queue is selected, its remaining
// selections are decreased.
// (Initial selection count is 1 for lowest priority, 2 for next lowest,
// and so on...)
//
// When a queue has no remaining selections, it is no longer selected, thus lower
// priority queues are selected less than higher priority ones.

typedef struct PRIORITY_THREAD_QUEUE {
    // Lower value -> Higher priority (similar to UNIX niceness)
    long priority;
    long remaining_queue_selections;
    THREAD_VECTOR threads; // Non-owning reference

} PRIORITY_THREAD_QUEUE;

static THREAD *queue_take_next_thread(PRIORITY_THREAD_QUEUE *self) {
    assert(self->threads.len > 0);
    THREAD *thread = self->threads.data[self->threads.len - 1];
    vector_pop(&self->threads);
    return thread;
}
static RESULT queue_add_thread(PRIORITY_THREAD_QUEUE *self, THREAD *thread) {
    for (long i = 0; i < self->threads.len; i++) {
        assert(self->threads.data[i] != thread);
    }
    return vector_insert(&self->threads, &thread, 0);
}

//==========================================================================*===

enum { KERNEL_PROCESS_PRIORITY = 20 };

static QUEUE_VECTOR s_queues = {0};
static PRIORITY_THREAD_QUEUE *s_current_queue; // Non-owning reference
static THREAD *s_running_thread;
static THREAD_VECTOR s_mutex_wait_threads = {0};
static PROCESS *s_kernel_process;

// If insert_after is NULL, queue will be inserted at front.
static RESULT alloc_queue(PRIORITY_THREAD_QUEUE **queue_out, PRIORITY_THREAD_QUEUE *insert_after, long priority) {
    RESULT res;
    enter_critical_section();
    long insert_idx = -1;
    for (long i = 0; i < s_queues.len; i++) {
        if (s_queues.data[i] == insert_after) {
            insert_idx = i + 1;
        }
    }
    assert(insert_after == NULL || insert_idx != -1);
    PRIORITY_THREAD_QUEUE *queue = heap_malloc(sizeof(PRIORITY_THREAD_QUEUE));
    if (queue != NULL) {
        queue->priority = priority;
        queue->remaining_queue_selections = 0;
        queue->threads = (THREAD_VECTOR){0};
    }
    if (queue == NULL) {
        res = RESULT_ERR_NOT_ENOUGH_MEM;
        goto out;
    }
    if (insert_after == NULL) {
        res = vector_insert(&(s_queues), &queue, 0);
    } else {
        res = vector_insert(&(s_queues), &queue, insert_idx);
    }
    if (res != RESULT_OK) {
        res = RESULT_ERR_NOT_ENOUGH_MEM;
        goto out;
    }
    res = RESULT_OK;
out:
    if (res != RESULT_OK) {
        if (queue != NULL) {
            heap_free(queue);
        }
    } else {
        *queue_out = queue;
    }
    leave_critical_section();
    return res;
}
static RESULT get_queue(PRIORITY_THREAD_QUEUE **queue_out, long priority) {
    enter_critical_section();
    PRIORITY_THREAD_QUEUE *insert_after = NULL;
    PRIORITY_THREAD_QUEUE *result_queue = NULL;
    bool should_insert_front = false;
    PRIORITY_THREAD_QUEUE *queue = NULL;
    if (s_queues.len != 0) {
        queue = s_queues.data[0];
        if (priority < queue->priority) {
            should_insert_front = true;
        }
    }
    if (!should_insert_front) {
        for (long i = 0; i < s_queues.len; i++) {
            PRIORITY_THREAD_QUEUE *queue = s_queues.data[i];
            PRIORITY_THREAD_QUEUE *next_queue = NULL;
            if (i + 1 < s_queues.len) {
                next_queue = s_queues.data[i + 1];
            }
            // Found the queue
            if (queue->priority == priority) {
                result_queue = queue;
                break;
            }
            // No more queue
            if (next_queue == NULL) {
                insert_after = queue;
                break;
            }
            // Given priority is between current and next queue's priority.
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
    // We have to reset the scheduler either because we are scheduling for
    // the first time, or every queue ran out of selections.
    enter_critical_section();
    long selection_count = s_queues.len;
    for (long i = 0; i < s_queues.len; i++) {
        PRIORITY_THREAD_QUEUE *queue = s_queues.data[i];
        queue->remaining_queue_selections = selection_count;
        selection_count--;
    }
    leave_critical_section();
}
static long find_next_queue_idx(long start_idx) {
    enter_critical_section();
    long count = s_queues.len;
    long next_queue_idx = -1;
    for (long i = 0; i < count; i++) {
        long idx = (start_idx + i) % count;
        PRIORITY_THREAD_QUEUE const *queue = s_queues.data[idx];
        if ((queue->remaining_queue_selections != 0 && queue->threads.len > 0)) {
            next_queue_idx = idx;
            break;
        }
    }
    leave_critical_section();
    return next_queue_idx;
}
// Returns NULL if there is no queue to switch to
static PRIORITY_THREAD_QUEUE *pick_next_queue(void) {
    enter_critical_section();
    long current_queue_idx = -1;
    for (long i = 0; i < s_queues.len; i++) {
        if (s_queues.data[i] == s_current_queue) {
            current_queue_idx = i;
        }
    }
    long queues_len = s_queues.len;
    if (queues_len == 0) {
        leave_critical_section();
        return NULL;
    }
    long start_idx = 0;
    if (0 <= current_queue_idx) {
        start_idx = (current_queue_idx + 1) % queues_len;
    }
    long next_queue_idx = find_next_queue_idx(start_idx);
    if (next_queue_idx == -1) {
        reset_queues();
        next_queue_idx = find_next_queue_idx(start_idx);
    }
    if (next_queue_idx == -1) {
        leave_critical_section();
        return NULL;
    }
    PRIORITY_THREAD_QUEUE *queue = s_queues.data[next_queue_idx];
    assert(queue->remaining_queue_selections != 0);
    queue->remaining_queue_selections--;
    s_current_queue = queue;
    leave_critical_section();
    return queue;
}
static THREAD *pick_next_task_from_mutex_wait_list(void) {
    enter_critical_section();
    THREAD *selected_thread = NULL;
    for (long i = 0; i < s_mutex_wait_threads.len; i++) {
        THREAD *thread = s_mutex_wait_threads.data[i];
        assert(thread->waiting_mutex != NULL);
        if (mutex_try_lock_impl(thread->waiting_mutex, thread->wait_lock_loc)) {
            vector_remove_by_item(&(s_mutex_wait_threads), &s_mutex_wait_threads.data[i]);
            selected_thread = thread;
            if (selected_thread->shutdown) {
                mutex_unlock(thread->waiting_mutex);
            }
            thread->waiting_mutex = NULL;
            // Since the list was mutated inside loop, we must get out of here
            break;
        }
    }
    leave_critical_section();
    return selected_thread;
}
static THREAD *pick_next_task(void) {
    enter_critical_section();
    THREAD *selected_thread = NULL;
    while (1) {
        selected_thread = pick_next_task_from_mutex_wait_list();
        if (selected_thread == NULL) {
            while (1) {
                PRIORITY_THREAD_QUEUE *queue = pick_next_queue();
                if (queue == NULL) {
                    break;
                }
                THREAD *thread = queue_take_next_thread(queue);
                if (thread == s_running_thread) {
                    continue;
                }
                if (thread == NULL) {
                    break;
                }
                selected_thread = thread;
                break;
            }
        }
        if ((selected_thread == NULL) || (!selected_thread->shutdown)) {
            break;
        }
        thread_destroy(selected_thread);
        selected_thread = NULL;
    }
    leave_critical_section();
    return selected_thread;
}
void sched_wait_mutex(MUTEX *mutex, SRC_LOC const *lock_loc) {
    enter_critical_section();

    assert(mutex_is_locked(mutex));
    assert(s_running_thread != NULL);
    memcpy(&s_running_thread->wait_lock_loc, lock_loc, sizeof(*lock_loc));
    assert(s_running_thread->waiting_mutex == NULL);
    s_running_thread->waiting_mutex = mutex;

    THREAD *next_thread = pick_next_task();
    assert(next_thread != NULL);
    THREAD *old_thread = s_running_thread;
    assert(next_thread != old_thread);

    RESULT res = vector_insert(&(s_mutex_wait_threads), &s_running_thread, 0);
    assert(res == RESULT_OK);
    s_running_thread = next_thread;
    thread_switch_to(old_thread, next_thread);

    leave_critical_section();
}
void sched_enqueue_thread(THREAD *thread) {
    enter_critical_section();
    PRIORITY_THREAD_QUEUE *queue = NULL;
    RESULT res = get_queue(&queue, thread->process->priority);
    assert(res == RESULT_OK);
    res = queue_add_thread(queue, thread);
    assert(res == RESULT_OK);
    leave_critical_section();
}
void sched_schedule(void) {
    enter_critical_section();
    THREAD *next_thread = pick_next_task();
    THREAD *old_thread;
    if (next_thread == NULL) {
        goto out;
    }
    // Note that it is safe to call sched_schedule() before calling
    // sched_initbootthread(), as long as it's called before creating
    // any other threads.
    // If there are no other threads to switch, we will never reach here,
    // so it doesn't trip below assert.

    assert(s_running_thread != NULL);
    sched_enqueue_thread(s_running_thread);
    old_thread = s_running_thread;
    assert(old_thread != NULL);
    assert(next_thread != old_thread);
    s_running_thread = next_thread;
    thread_switch_to(old_thread, next_thread);
out:
    leave_critical_section();
}
void sched_init_initial_process(void) {
    assert(s_running_thread == NULL);
    // Init values for thread is not used, as those are only used for fresh new
    // threads, and boot thread is what we are running now.
    RESULT res = process_create(&s_kernel_process, false);
    assert(res == RESULT_OK);
    res = thread_create(&s_running_thread, s_kernel_process, 0, NULL, NULL);
    assert(res == RESULT_OK);
    s_running_thread->process->priority = KERNEL_PROCESS_PRIORITY;
}

static void show_process(PROCESS *process, THREAD_VECTOR const *threads) {
    printf(
        "|-+ Process %08lx [Addrspace %08lx, Priority %ld, RefCount %ld, Type %s]\n",
        (long)(uintptr_t)process,
        (long)(uintptr_t)process->addrspace,
        (long)(uintptr_t)process->priority,
        (long)(uintptr_t)process_get_ref_count(process),
        process->addrspace->is_user ? "USER" : "KERNEL");
    // Show threads of this process
    for (long i = 0; i < threads->len; i++) {
        THREAD *thread = threads->data[i];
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
        printf(
            "| |-- Thread %08lx [HALThread %08lx, StackObj %08lx, Status %s]\n",
            (long)(uintptr_t)thread,
            (long)(uintptr_t)thread->hal_thread,
            (long)(uintptr_t)thread->stack_obj,
            status);
        if (thread->waiting_mutex != NULL) {
            printf(
                "| |   > Mutex %08lx Lock requested by %s:%d (%s)\n",
                (long)(uintptr_t)thread->waiting_mutex,
                thread->wait_lock_loc.file_name,
                thread->wait_lock_loc.line,
                thread->wait_lock_loc.func_name);
        }
    }
}
void sched_show(void) {
    enter_critical_section();
    printf("# Scheduler information\n\n");
    printf("1. Scheduler queues\n");
    for (long i = 0; i < s_queues.len; i++) {
        PRIORITY_THREAD_QUEUE *queue = s_queues.data[i];
        printf(
            "+ Queue %08lx [Opportunities %ld, Priority %ld, %ld Thread(s)]\n",
            (long)(uintptr_t)queue, queue->remaining_queue_selections, queue->priority, queue->threads.len);
        // Show processes using list of threads
        for (long i = 0; i < queue->threads.len; i++) {
            PROCESS *process = queue->threads.data[i]->process;
            bool found_same = false;
            for (long j = 0; j < i; j++) {
                if (queue->threads.data[j]->process == process) {
                    found_same = true;
                    continue;
                }
            }
            if (found_same) {
                continue;
            }
            show_process(process, &queue->threads);
        }
        if (i + 1 < s_queues.len) {
            printf("| |\n");
        }
    }
    printf("\n");
    printf("2. Running process\n");

    THREAD *running_thread = s_running_thread;
    THREAD_VECTOR running_threads = {0};
    RESULT res = vector_push(&(running_threads), &running_thread);
    assert(res == RESULT_OK);
    show_process(running_thread->process, &running_threads);

    printf("\n");
    printf("3. Processes containing mutex-wait threads\n");
    for (long i = 0; i < s_mutex_wait_threads.len; i++) {
        PROCESS *process = s_mutex_wait_threads.data[i]->process;
        show_process(process, &s_mutex_wait_threads);
    }
    printf("\n");
    leave_critical_section();
}

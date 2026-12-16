/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <kernel/hal.hh>
#include <kernel/mem/vmm.hh>
#include <kernel/result.hh>
#include <kernel/tasks/mutex.hh>
#include <kernel/tasks/process.hh>
#include <kernel/tasks/sched.hh>
#include <kernel/tasks/thread.hh>
#include <new.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.hh>
#include <toolbox/base.hh>
#include <toolbox/memory.hh>
#include <vector.hh>

/*
 * Each queue has associated priority, and when selecting the next thread we
 * start from lowest priority, but every time a queue is selected, its remaining
 * selections are decreased.
 * (Initial selection count is 1 for lowest priority, 2 for next lowest,
 * and so on...)
 *
 * When a queue has no remaining selections, it is no longer selected, thus lower
 * priority queues are selected less than higher priority ones.
 */

struct PRIORITY_THREAD_QUEUE {
    /* Lower value -> Higher priority (similar to UNIX niceness) */
    long priority;
    long remaining_queue_selections;
    tb::VECTOR<krnl::THREAD *> threads; /* Non-owning reference */

    explicit PRIORITY_THREAD_QUEUE(long priority) : priority(priority), remaining_queue_selections(0), threads() {}

    void reset_remaining_queue_selections(long selection_count) {
        this->remaining_queue_selections = selection_count;
    }
    bool can_schedule(void) const {
        return this->remaining_queue_selections != 0 && 0 < this->threads.len();
    }
    void consume_queue_selection(void) {
        tb_assert(this->remaining_queue_selections != 0);
        this->remaining_queue_selections--;
    }
    krnl::THREAD *take_next_thread(void) {
        tb_assert(0 < this->threads.len());
        krnl::THREAD *thread = this->threads[this->threads.len() - 1];
        this->threads.pop();
        return thread;
    }
    krnl::RESULT add_thread(krnl::THREAD *thread) {
        for (long i = 0; i < this->threads.len(); i++) {
            tb_assert(this->threads[i] != thread);
        }
        return this->threads.insert(&thread, 0);
    }
};

/******************************************************************************/

enum { KERNEL_PROCESS_PRIORITY = 20 };

static tb::VECTOR<PRIORITY_THREAD_QUEUE *> s_queues;
static PRIORITY_THREAD_QUEUE *s_current_queue; /* Non-owning reference */
static krnl::THREAD *s_running_thread;
static tb::VECTOR<krnl::THREAD *> s_mutex_wait_threads; /* Non-owning reference */
static krnl::PROCESS *s_kernel_process;

/* If insert_after is NULL, queue will be inserted at front. */
static krnl::RESULT alloc_queue(PRIORITY_THREAD_QUEUE **queue_out, PRIORITY_THREAD_QUEUE *insert_after, long priority) {
    krnl::RESULT res;
    enter_critical_section();
    long insert_idx = -1;
    for (long i = 0; i < s_queues.len(); i++) {
        if (s_queues[i] == insert_after) {
            insert_idx = i + 1;
        }
    }
    tb_assert(insert_after == NULL || insert_idx != -1);
    PRIORITY_THREAD_QUEUE *queue = new (NOTHROW) PRIORITY_THREAD_QUEUE(priority);
    if (queue == NULL) {
        res = krnl::RESULT_ERR_NOT_ENOUGH_MEM;
        goto out;
    }
    if (insert_after == NULL) {
        res = s_queues.insert(&queue, 0);
    } else {
        res = s_queues.insert(&queue, insert_idx);
    }
    if (res != krnl::RESULT_OK) {
        res = krnl::RESULT_ERR_NOT_ENOUGH_MEM;
        goto out;
    }
    res = krnl::RESULT_OK;
out:
    if (res != krnl::RESULT_OK) {
        if (queue != NULL) {
            delete queue;
        }
    } else {
        *queue_out = queue;
    }
    leave_critical_section();
    return res;
}
static krnl::RESULT get_queue(PRIORITY_THREAD_QUEUE **queue_out, long priority) {
    enter_critical_section();
    PRIORITY_THREAD_QUEUE *insert_after = NULL;
    PRIORITY_THREAD_QUEUE *result_queue = NULL;
    bool should_insert_front = false;
    PRIORITY_THREAD_QUEUE *queue = NULL;
    if (s_queues.len() != 0) {
        queue = s_queues[0];
        if (priority < queue->priority) {
            should_insert_front = true;
        }
    }
    if (!should_insert_front) {
        for (long i = 0; i < s_queues.len(); i++) {
            PRIORITY_THREAD_QUEUE *queue = s_queues[i];
            PRIORITY_THREAD_QUEUE *next_queue = NULL;
            if (i + 1 < s_queues.len()) {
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
    krnl::RESULT res;
    if (result_queue != NULL) {
        *queue_out = result_queue;
        res = krnl::RESULT_OK;
    } else {
        res = alloc_queue(queue_out, insert_after, priority);
    }
    leave_critical_section();
    return res;
}
static void reset_queues(void) {
    /*
     * We have to reset the scheduler either because we are scheduling for
     * the first time, or every queue ran out of selections.
     */
    enter_critical_section();
    long selection_count = s_queues.len();
    for (long i = 0; i < s_queues.len(); i++) {
        PRIORITY_THREAD_QUEUE *queue = s_queues[i];
        queue->reset_remaining_queue_selections(selection_count);
        selection_count--;
    }
    leave_critical_section();
}
static long find_next_queue_idx(long start_idx) {
    enter_critical_section();
    long count = s_queues.len();
    long next_queue_idx = -1;
    for (long i = 0; i < count; i++) {
        long idx = (start_idx + i) % count;
        PRIORITY_THREAD_QUEUE const *queue = s_queues[idx];
        if (queue->can_schedule()) {
            next_queue_idx = idx;
            break;
        }
    }
    leave_critical_section();
    return next_queue_idx;
}
/* Returns NULL if there is no queue to switch to */
static PRIORITY_THREAD_QUEUE *pick_next_queue(void) {
    enter_critical_section();
    long current_queue_idx = -1;
    for (long i = 0; i < s_queues.len(); i++) {
        if (s_queues[i] == s_current_queue) {
            current_queue_idx = i;
        }
    }
    long queues_len = s_queues.len();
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
    PRIORITY_THREAD_QUEUE *queue = s_queues[next_queue_idx];
    queue->consume_queue_selection();
    s_current_queue = queue;
    leave_critical_section();
    return queue;
}
static krnl::THREAD *pick_next_task_from_mutex_wait_list(void) {
    enter_critical_section();
    krnl::THREAD *selected_thread = NULL;
    for (long i = 0; i < s_mutex_wait_threads.len(); i++) {
        krnl::THREAD *thread = s_mutex_wait_threads[i];
        tb_assert(thread->waiting_mutex != NULL);
        if (thread->waiting_mutex->try_lock(thread->wait_lock_loc)) {
            s_mutex_wait_threads.remove_by_item(&s_mutex_wait_threads[i]);
            selected_thread = thread;
            if (selected_thread->shutdown) {
                thread->waiting_mutex->unlock();
            }
            thread->waiting_mutex = NULL;
            /* Since the list was mutated inside loop, we must get out of here */
            break;
        }
    }
    leave_critical_section();
    return selected_thread;
}
static krnl::THREAD *pick_next_task(void) {
    enter_critical_section();
    krnl::THREAD *selected_thread = NULL;
    while (1) {
        selected_thread = pick_next_task_from_mutex_wait_list();
        if (selected_thread == NULL) {
            while (1) {
                PRIORITY_THREAD_QUEUE *queue = pick_next_queue();
                if (queue == NULL) {
                    break;
                }
                krnl::THREAD *thread = queue->take_next_thread();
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
        delete selected_thread;
        selected_thread = NULL;
    }
    leave_critical_section();
    return selected_thread;
}
void krnl::sched::wait_mutex(krnl::MUTEX &mutex, tb::SRC_LOC const &lock_loc) {
    enter_critical_section();

    tb_assert(mutex.is_locked());
    tb_assert(s_running_thread != NULL);
    tb::memory::copy(&s_running_thread->wait_lock_loc, &lock_loc, sizeof(lock_loc));
    tb_assert(s_running_thread->waiting_mutex == NULL);
    s_running_thread->waiting_mutex = &mutex;

    krnl::THREAD *next_thread = pick_next_task();
    tb_assert(next_thread != NULL);
    krnl::THREAD *old_thread = s_running_thread;
    tb_assert(next_thread != old_thread);

    krnl::RESULT res = s_mutex_wait_threads.insert(&s_running_thread, 0);
    tb_assert(res == krnl::RESULT_OK);
    s_running_thread = next_thread;
    old_thread->switch_to(*next_thread);

    leave_critical_section();
}
void krnl::sched::enqueue_thread(krnl::THREAD *thread) {
    enter_critical_section();
    PRIORITY_THREAD_QUEUE *queue = NULL;
    krnl::RESULT res = get_queue(&queue, thread->process->priority);
    tb_assert(res == krnl::RESULT_OK);
    res = queue->add_thread(thread);
    tb_assert(res == krnl::RESULT_OK);
    leave_critical_section();
}
void krnl::sched::schedule(void) {
    enter_critical_section();
    krnl::THREAD *next_thread = pick_next_task();
    krnl::THREAD *old_thread;
    if (next_thread == NULL) {
        goto out;
    }
    /*
     * Note that it is safe to call krnl::sched::schedule() before calling
     * sched_initbootthread(), as long as it's called before creating
     * any other threads.
     * If there are no other threads to switch, we will never reach here,
     * so it doesn't trip below assert.
     */
    tb_assert(s_running_thread != NULL);
    krnl::sched::enqueue_thread(s_running_thread);
    old_thread = s_running_thread;
    tb_assert(old_thread != NULL);
    tb_assert(next_thread != old_thread);
    s_running_thread = next_thread;
    old_thread->switch_to(*next_thread);
out:
    leave_critical_section();
}
void krnl::sched::init_initial_process(void) {
    tb_assert(s_running_thread == NULL);
    /*
     * Init values for thread is not used, as those are only used for fresh new
     * threads, and boot thread is what we are running now.
     */
    krnl::RESULT res = krnl::PROCESS::create(&s_kernel_process, false);
    tb_assert(res == krnl::RESULT_OK);
    res = krnl::THREAD::create(&s_running_thread, *s_kernel_process, 0, NULL, NULL);
    tb_assert(res == krnl::RESULT_OK);
    s_running_thread->process->priority = KERNEL_PROCESS_PRIORITY;
}

static void show_process(krnl::PROCESS *process, tb::VECTOR<krnl::THREAD *> const &threads) {
    tb_printf(
        "|-+ Process %08lx [Addrspace %08lx, Priority %ld, RefCount %ld, Type %s]\n",
        (long)(uintptr_t)process,
        (long)(uintptr_t)process->addrspace,
        (long)(uintptr_t)process->priority,
        (long)(uintptr_t)process->get_ref_count(),
        process->addrspace->is_user ? "USER" : "KERNEL");
    /* Show threads of this process */
    for (long i = 0; i < threads.len(); i++) {
        krnl::THREAD *thread = threads[i];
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
            (long)(uintptr_t)thread->stack_obj,
            status);
        if (thread->waiting_mutex != NULL) {
            tb_printf(
                "| |   > Mutex %08lx Lock requested by %s:%d (%s)\n",
                (long)(uintptr_t)thread->waiting_mutex,
                thread->wait_lock_loc.file_name,
                thread->wait_lock_loc.line,
                thread->wait_lock_loc.func_name);
        }
    }
}
void krnl::sched::show(void) {
    enter_critical_section();
    tb_printf("# Scheduler information\n\n");
    tb_printf("1. Scheduler queues\n");
    for (long i = 0; i < s_queues.len(); i++) {
        PRIORITY_THREAD_QUEUE *queue = s_queues[i];
        tb_printf(
            "+ Queue %08lx [Opportunities %ld, Priority %ld, %ld Thread(s)]\n",
            (long)(uintptr_t)queue, queue->remaining_queue_selections, queue->priority, queue->threads.len());
        /* Show processes using list of threads */
        for (long i = 0; i < queue->threads.len(); i++) {
            krnl::PROCESS *process = queue->threads[i]->process;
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
            show_process(process, queue->threads);
        }
        if (i + 1 < s_queues.len()) {
            tb_printf("| |\n");
        }
    }
    tb_printf("\n");
    tb_printf("2. Running process\n");

    krnl::THREAD *running_thread = s_running_thread;
    tb::VECTOR<krnl::THREAD *> running_threads;
    krnl::RESULT res = running_threads.push(&running_thread);
    tb_assert(res == krnl::RESULT_OK);
    show_process(running_thread->process, running_threads);

    tb_printf("\n");
    tb_printf("3. Processes containing mutex-wait threads\n");
    for (long i = 0; i < s_mutex_wait_threads.len(); i++) {
        krnl::PROCESS *process = s_mutex_wait_threads[i]->process;
        show_process(process, s_mutex_wait_threads);
    }
    tb_printf("\n");
    leave_critical_section();
}

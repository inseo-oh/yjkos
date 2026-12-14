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
 * start from lowest priority, but every time a queue is selected, remaining
 * opportunities is decreased.
 * (Initial opportunities count is 1 for lowest priority, 2 for next lowest,
 * and so on...)
 *
 * When opportunities become zero, that queue is no longer selected, thus lower
 * priority queues are selected less than higher priority ones.
 */

struct QUEUE {
    /* Lower value -> Higher priority (similar to UNIX niceness) */
    long priority;
    long opportunities;
    tb::VECTOR<krnl::THREAD *> threads; /* Non-owning reference */

    explicit QUEUE(long priority) : priority(priority), opportunities(0), threads() {}

    void reset_opportunities(long count) {
        this->opportunities = count;
    }
    bool can_schedule(void) const {
        return this->opportunities != 0 && 0 < this->threads.len();
    }
    void consume_opportunity(void) {
        tb_assert(this->opportunities != 0);
        this->opportunities--;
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

static tb::VECTOR<QUEUE *> s_queues;
static QUEUE *s_current_queue; /* Non-owning reference */
static krnl::THREAD *s_running_thread;
static tb::VECTOR<krnl::THREAD *> s_mutex_wait_threads; /* Non-owning reference */
static krnl::PROCESS *s_kernel_process;

/* If insert_after is NULL, queue will be inserted at front. */
static krnl::RESULT alloc_queue(QUEUE **queue_out, QUEUE *insert_after, long priority) {
    krnl::RESULT res;
    enter_critical_section();
    long insert_idx = -1;
    for (long i = 0; i < s_queues.len(); i++) {
        if (s_queues[i] == insert_after) {
            insert_idx = i + 1;
        }
    }
    tb_assert(insert_after == NULL || insert_idx != -1);
    QUEUE *queue = new (NOTHROW) QUEUE(priority);
    if (queue == NULL) {
        res = krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
        goto out;
    }
    if (insert_after == NULL) {
        res = s_queues.insert(&queue, 0);
    } else {
        res = s_queues.insert(&queue, insert_idx);
    }
    if (res != krnl::RESULT_OK) {
        res = krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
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
static krnl::RESULT get_queue(QUEUE **queue_out, long priority) {
    enter_critical_section();
    QUEUE *insert_after = NULL;
    QUEUE *result_queue = NULL;
    bool should_insert_front = false;
    QUEUE *queue = NULL;
    if (s_queues.len() != 0) {
        queue = s_queues[0];
        if (priority < queue->priority) {
            should_insert_front = true;
        }
    }
    if (!should_insert_front) {
        for (long i = 0; i < s_queues.len(); i++) {
            QUEUE *queue = s_queues[i];
            QUEUE *next_queue = NULL;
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
     * the first time, or every queue ran out of opportunities.
     */
    enter_critical_section();
    long opportunities = s_queues.len();
    for (long i = 0; i < s_queues.len(); i++) {
        QUEUE *queue = s_queues[i];
        queue->reset_opportunities(opportunities);
        opportunities--;
    }
    leave_critical_section();
}
static long find_next_queue_index(long start_index) {
    enter_critical_section();
    long count = s_queues.len();
    long res_idx = -1;
    for (long i = 0; i < count; i++) {
        long index = (start_index + i) % count;
        QUEUE const *queue = s_queues[index];
        if (queue->can_schedule()) {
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
    for (long i = 0; i < s_queues.len(); i++) {
        if (s_queues[i] == s_current_queue) {
            curr_queue_index = i;
        }
    }
    long queues_len = s_queues.len();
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
    queue->consume_opportunity();
    s_current_queue = queue;
    leave_critical_section();
    return queue;
}
static krnl::THREAD *pick_next_task_from_mutex_wait_list(void) {
    enter_critical_section();
    krnl::THREAD *result = NULL;
    for (long i = 0; i < s_mutex_wait_threads.len(); i++) {
        krnl::THREAD *thread = s_mutex_wait_threads[i];
        tb_assert(thread->waiting_mutex != NULL);
        if (thread->waiting_mutex->try_lock(thread->waiting_mutex_requested_by)) {
            s_mutex_wait_threads.remove_by_item(&s_mutex_wait_threads[i]);
            result = thread;
            if (result->shutdown) {
                thread->waiting_mutex->unlock();
            }
            thread->waiting_mutex = NULL;
            /* Since the list was mutated inside loop, we must get out of here */
            break;
        }
    }
    leave_critical_section();
    return result;
}
static krnl::THREAD *pick_next_task(void) {
    enter_critical_section();
    krnl::THREAD *result = NULL;
    while (1) {
        result = pick_next_task_from_mutex_wait_list();
        if (result == NULL) {
            while (1) {
                QUEUE *queue = pick_next_queue();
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
                result = thread;
                break;
            }
        }
        if ((result == NULL) || (!result->shutdown)) {
            break;
        }
        delete result;
        result = NULL;
    }
    leave_critical_section();
    return result;
}
void krnl::sched::wait_mutex(krnl::MUTEX &mutex, tb::SOURCE_LOCATION const &lock_source) {
    enter_critical_section();

    tb_assert(mutex.is_locked());
    tb_assert(s_running_thread != NULL);
    tb::memory::copy(&s_running_thread->waiting_mutex_requested_by, &lock_source, sizeof(lock_source));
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
void krnl::sched::queue(krnl::THREAD *thread) {
    enter_critical_section();
    QUEUE *queue = NULL;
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
    krnl::sched::queue(s_running_thread);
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
        (long)(uintptr_t)process->reference_count(),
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
void krnl::sched::show(void) {
    enter_critical_section();
    tb_printf("# Scheduler information\n\n");
    tb_printf("1. Scheduler queues\n");
    for (long i = 0; i < s_queues.len(); i++) {
        QUEUE *queue = s_queues[i];
        tb_printf(
            "+ Queue %08lx [Opportunities %ld, Priority %ld, %ld Thread(s)]\n",
            (long)(uintptr_t)queue, queue->opportunities, queue->priority, queue->threads.len());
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

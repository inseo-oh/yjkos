/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <kernel/diagshell.h>
#include <kernel/hal.h>
#include <kernel/kernel.h>
#include <kernel/lib.h>
#include <kernel/mem.h>
#include <kernel/tasks.h>
#include <stdint.h>

static void multithreading_test(void);
static void thread_context_switch_test(void);
static void thread_priority_test(void);
static void mutex_try_lock_test(void);
static void mutex_try_lock_thread_test(void);
static void independent_mutex_test(void);
static void same_priority_round_robin_test(void);
static void multithreading_stress_test(void);
static void user_mode_multithreading_test(void);

void kmain(void) {
    kprintf("This kernel image has been built at %s %s.\n", __DATE__, __TIME__);
    RESULT res = kmalloc_expand_heap();
    if (res != RESULT_OK) {
        kprintf("Warning: Unable to expand heap: ERROR %08lx", (long)res);
    }
    syscall_init();
    sched_init_initial_process();
    same_priority_round_robin_test();
    multithreading_stress_test();
    thread_priority_test();
    mutex_try_lock_test();
    multithreading_test();
    mutex_try_lock_thread_test();
    independent_mutex_test();
    thread_context_switch_test();
    user_mode_multithreading_test();
    kprintf("Welcome to YJKernel\n");
    diagshell();
}

char const *kstrerror(RESULT result) {
    switch (result) {
    case RESULT_OK:
        return "Operation completed successfully";
    case RESULT_ERR_TIMEOUT:
        return "Operation timed out";
    case RESULT_ERR_IO:
        return "Input/Output operation failed";
    case RESULT_ERR_NON_PRESENT_PAGE:
        return "Requested memory page is not present";
    case RESULT_ERR_ACCESS_VIOLATION:
        return "Access to the requested access was denied";
    case RESULT_ERR_NOT_ENOUGH_MEMORY:
        return "Insufficient memory is available";
    case RESULT_ERR_INVALID_EXECUTABLE:
        return "Executable image is invalid";
    case RESULT_ERR_ILLEGAL_POINTER:
        return "Pointer value is invalid";
    case RESULT_ERR_DSH_INVALID_NAME_OR_ARGS:
        return "Command or operand not recognized";
    case RESULT_ERR_DSH_AMBIGUOUS_COMMAND:
        return "Command or operand is ambiguous";
    }
    return "Unrecognized error code";
}

/* ticktime *******************************************************************/
static uint64_t s_ticktime;

uint64_t ticktime_load(void) {
    return __atomic_load_n(&s_ticktime, __ATOMIC_RELAXED);
}
void ticktime_increment(void) {
    __atomic_fetch_add(&s_ticktime, 1, __ATOMIC_RELAXED);
}

/* hcf() **********************************************************************/
void hcf(void) {
    hal_cli();
    while (1) {
        hal_hlt();
    }
}

/* kprintf() ******************************************************************/
void _putchar(char character) {
    hal_console_write(character);
}

/* kassert() ******************************************************************/
void kassert_fail__(const char *expr, const char *file, int line) {
    kprintf("Assertion failed: %s at %s:%d", expr, file, line);
    while (1) {
    }
}

/* panic() ********************************************************************/

void panic(char const *msg) {
    hal_cli();
    kprintf("\n");
    kprintf("\n");
    kprintf("whoops - system panic!()ed\n");
    kprintf("> %s\n", msg);
    hal_stacktrace_for_current();
    kprintf("\n");
    kprintf("System halted. Please restart the system.\n");
    kprintf("\n");
    hcf();
}

/* pstring ********************************************************************/
void pmemcpy_in(void *dest, PHYS_PTR src, long len, bool cache_inhibit) {
    enter_critical_section();
    PHYS_PTR src_page = {align_down(src.addr, hal_mmu_page_size)};
    long offset = src.addr - src_page.addr;
    uint8_t *dest_byte = dest;
    long copy_len;
    for (long i = 0; i < len; dest_byte += copy_len, src_page.addr += hal_mmu_page_size, i += copy_len, offset = 0) {
        copy_len = len - i;
        long max_len = hal_mmu_page_size - offset;
        if (max_len < copy_len) {
            copy_len = max_len;
        }
        hal_mmu_scratch_map(src_page, cache_inhibit);
        kmemcpy(dest_byte, (char *)hal_mmu_scratch_map_base() + offset, copy_len);
    }
    leave_critical_section();
}
void pmemcpy_out(PHYS_PTR dest, void const *src, long len, bool cache_inhibit) {
    enter_critical_section();
    PHYS_PTR dest_page = {align_down(dest.addr, hal_mmu_page_size)};
    long offset = dest.addr - dest_page.addr;
    uint8_t const *src_byte = src;
    long copy_len;
    for (long i = 0; i < len; src_byte += copy_len, dest_page.addr += hal_mmu_page_size, i += copy_len, offset = 0) {
        long max_len = hal_mmu_page_size - offset;
        copy_len = len - i;
        if (max_len < copy_len) {
            copy_len = max_len;
        }
        hal_mmu_scratch_map(dest_page, cache_inhibit);
        kmemcpy((char *)hal_mmu_scratch_map_base() + offset, src_byte, copy_len);
    }
    leave_critical_section();
}
void pmemset(PHYS_PTR dest, int byte, long len, bool cache_inhibit) {
    enter_critical_section();
    PHYS_PTR dest_page = {align_down(dest.addr, hal_mmu_page_size)};
    long offset = dest.addr - dest_page.addr;
    long copy_len;
    for (long i = 0; i < len; dest_page.addr += hal_mmu_page_size, i += copy_len, offset = 0) {
        long max_len = hal_mmu_page_size - offset;
        copy_len = len - i;
        if (max_len < copy_len) {
            copy_len = max_len;
        }
        hal_mmu_scratch_map(dest_page, cache_inhibit);
        kmemset((char *)hal_mmu_scratch_map_base() + offset, byte, copy_len);
    }
    leave_critical_section();
}
uint8_t ppeek8(PHYS_PTR at, bool cache_inhibit) {
    uint8_t result;
    pmemcpy_in(&result, at, sizeof(result), cache_inhibit);
    return result;
}
uint16_t ppeek16(PHYS_PTR at, bool cache_inhibit) {
    uint16_t result;
    pmemcpy_in(&result, at, sizeof(result), cache_inhibit);
    return result;
}
uint32_t ppeek32(PHYS_PTR at, bool cache_inhibit) {
    uint32_t result;
    pmemcpy_in(&result, at, sizeof(result), cache_inhibit);
    return result;
}
void ppoke8(PHYS_PTR to, uint8_t val, bool cache_inhibit) {
    pmemcpy_out(to, &val, sizeof(val), cache_inhibit);
}
void ppoke16(PHYS_PTR to, uint16_t val, bool cache_inhibit) {
    pmemcpy_out(to, &val, sizeof(val), cache_inhibit);
}
void ppoke32(PHYS_PTR to, uint32_t val, bool cache_inhibit) {
    pmemcpy_out(to, &val, sizeof(val), cache_inhibit);
}
void pmemcpy(PHYS_PTR dest, PHYS_PTR src, long len, bool cache_inhibit) {
    for (long i = 0; i < len; i++) {
        PHYS_PTR dest_ptr = {dest.addr + i};
        PHYS_PTR src_ptr = {src.addr + i};
        ppoke8(dest_ptr, ppeek8(src_ptr, cache_inhibit), cache_inhibit);
    }
}

/*******************************************************************************
 * Multithreading smoke test
 *
 * Creates a few kernel threads that update shared state under a mutex. The
 * boot thread waits for all workers to finish their updates; workers then
 * sleep until the kernel is restarted because thread termination is not yet
 * implemented.
 ******************************************************************************/
#define MULTITHREADING_TEST_THREAD_COUNT 3
#define MULTITHREADING_TEST_ITERATIONS 1000
#define MULTITHREADING_TEST_STACK_SIZE 4096

static MUTEX s_multithreading_test_mutex;
static long s_multithreading_test_shared_count;
static _Atomic long s_multithreading_test_started_count;
static _Atomic long s_multithreading_test_finished_count;
static PROCESS *s_multithreading_test_process;

static void multithreading_test_worker(void *data) {
    long worker_id = (long)(uintptr_t)data;
    __atomic_fetch_add(&s_multithreading_test_started_count, 1, __ATOMIC_RELEASE);
    /* The boot thread holds this mutex until every worker reaches this point. */
    mutex_lock(&s_multithreading_test_mutex);
    mutex_unlock(&s_multithreading_test_mutex);
    for (long i = 0; i < MULTITHREADING_TEST_ITERATIONS; i++) {
        mutex_lock(&s_multithreading_test_mutex);
        s_multithreading_test_shared_count++;
        mutex_unlock(&s_multithreading_test_mutex);
    }
    mutex_lock(&s_multithreading_test_mutex);
    kprintf("[thread test] worker %ld finished\n", worker_id);
    mutex_unlock(&s_multithreading_test_mutex);
    __atomic_fetch_add(&s_multithreading_test_finished_count, 1, __ATOMIC_RELEASE);

    /* Thread exit/reaping is not implemented yet. */
    while (1) {
        hal_hlt();
    }
}

static void multithreading_test(void) {
    kprintf("[thread test] starting %d workers with mutex contention\n", MULTITHREADING_TEST_THREAD_COUNT);
    RESULT res = process_create(&s_multithreading_test_process, false);
    kassert(res == RESULT_OK);
    s_multithreading_test_process->priority = 20;

    /* Hold the lock so workers have to wait and be resumed by the scheduler. */
    mutex_lock(&s_multithreading_test_mutex);
    for (long i = 0; i < MULTITHREADING_TEST_THREAD_COUNT; i++) {
        THREAD *thread = NULL;
        res = thread_create(
            &thread,
            s_multithreading_test_process,
            MULTITHREADING_TEST_STACK_SIZE,
            multithreading_test_worker,
            (void *)(uintptr_t)i);
        kassert(res == RESULT_OK);
        sched_queue(thread);
    }

    while (__atomic_load_n(&s_multithreading_test_started_count, __ATOMIC_ACQUIRE) != MULTITHREADING_TEST_THREAD_COUNT) {
        hal_hlt();
    }
    mutex_unlock(&s_multithreading_test_mutex);

    while (__atomic_load_n(&s_multithreading_test_finished_count, __ATOMIC_ACQUIRE) != MULTITHREADING_TEST_THREAD_COUNT) {
        hal_hlt();
    }

    long expected_count = MULTITHREADING_TEST_THREAD_COUNT * MULTITHREADING_TEST_ITERATIONS;
    kassert(s_multithreading_test_shared_count == expected_count);
    kprintf("[thread test] PASS: mutex contention, shared count = %ld\n", s_multithreading_test_shared_count);
}

/*******************************************************************************
 * Thread preemption, register preservation, and stack preservation test
 ******************************************************************************/
#define CONTEXT_TEST_THREAD_COUNT 3
#define CONTEXT_TEST_TICKS 20
#define CONTEXT_TEST_CANARY_COUNT 16

static _Atomic long s_context_test_finished_count;

static uint32_t context_test_canary_value(long worker_id, long index) {
    return 0xc0ffee00u ^ ((uint32_t)worker_id << 8) ^ (uint32_t)index;
}

static bool context_switch_registers_preserved(void) {
    uint32_t result = 0;
    uintptr_t saved_ebp;
    __asm__ volatile(
        "movl %%ebp, %1\n"
        "movl $0x13579bdf, %%ebx\n"
        "movl $0x2468ace0, %%esi\n"
        "movl $0x5a5aa5a5, %%edi\n"
        "movl $8, %%ecx\n"
        "1:\n"
        "hlt\n"
        "cmpl $0x13579bdf, %%ebx\n"
        "jne 2f\n"
        "cmpl $0x2468ace0, %%esi\n"
        "jne 2f\n"
        "cmpl $0x5a5aa5a5, %%edi\n"
        "jne 2f\n"
        "cmpl %1, %%ebp\n"
        "jne 2f\n"
        "decl %%ecx\n"
        "jnz 1b\n"
        "movl $1, %0\n"
        "jmp 3f\n"
        "2:\n"
        "movl $0, %0\n"
        "3:\n"
        : "=m"(result), "=m"(saved_ebp)
        :
        : "ebx", "esi", "edi", "ecx", "memory", "cc");
    return result != 0;
}

static void context_switch_test_worker(void *data) {
    long worker_id = (long)(uintptr_t)data;
    volatile uint32_t stack_canary[CONTEXT_TEST_CANARY_COUNT];
    kassert(context_switch_registers_preserved());
    for (long i = 0; i < CONTEXT_TEST_CANARY_COUNT; i++) {
        stack_canary[i] = context_test_canary_value(worker_id, i);
    }

    uint64_t start_tick = ticktime_load();
    while (ticktime_load() - start_tick < CONTEXT_TEST_TICKS) {
        for (long i = 0; i < CONTEXT_TEST_CANARY_COUNT; i++) {
            kassert(stack_canary[i] == context_test_canary_value(worker_id, i));
        }
    }

    for (long i = 0; i < CONTEXT_TEST_CANARY_COUNT; i++) {
        kassert(stack_canary[i] == context_test_canary_value(worker_id, i));
    }

    mutex_lock(&s_multithreading_test_mutex);
    kprintf("[thread test] context worker %ld finished\n", worker_id);
    mutex_unlock(&s_multithreading_test_mutex);
    __atomic_fetch_add(&s_context_test_finished_count, 1, __ATOMIC_RELEASE);

    /* Thread exit/reaping is not implemented yet. */
    while (1) {
        hal_hlt();
    }
}

static void thread_context_switch_test(void) {
    kprintf("[thread test] starting preemption and stack checks\n");
    for (long i = 0; i < CONTEXT_TEST_THREAD_COUNT; i++) {
        THREAD *thread = NULL;
        RESULT res = thread_create(
            &thread,
            s_multithreading_test_process,
            MULTITHREADING_TEST_STACK_SIZE,
            context_switch_test_worker,
            (void *)(uintptr_t)i);
        kassert(res == RESULT_OK);
        sched_queue(thread);
    }

    while (__atomic_load_n(&s_context_test_finished_count, __ATOMIC_ACQUIRE) != CONTEXT_TEST_THREAD_COUNT) {
        hal_hlt();
    }
    kprintf("[thread test] PASS: preemption, callee-saved registers, and stack canaries\n");
}

/*******************************************************************************
 * Scheduler priority test
 ******************************************************************************/
#define PRIORITY_TEST_HIGH_PRIORITY 10
#define PRIORITY_TEST_LOW_PRIORITY 20
#define PRIORITY_TEST_DURATION_TICKS 60

static PROCESS *s_priority_test_high_process;
static PROCESS *s_priority_test_low_process;
static _Atomic long s_priority_test_high_runs;
static _Atomic long s_priority_test_low_runs;
static _Atomic long s_priority_test_stop;
static _Atomic long s_priority_test_finished_count;

static void priority_test_worker(void *data) {
    bool is_high_priority = (uintptr_t)data == 0;
    _Atomic long *run_count = is_high_priority ? &s_priority_test_high_runs : &s_priority_test_low_runs;
    while (!__atomic_load_n(&s_priority_test_stop, __ATOMIC_ACQUIRE)) {
        __atomic_fetch_add(run_count, 1, __ATOMIC_RELAXED);
        hal_hlt();
    }
    __atomic_fetch_add(&s_priority_test_finished_count, 1, __ATOMIC_RELEASE);

    /* Thread exit/reaping is not implemented yet. */
    while (1) {
        hal_hlt();
    }
}

static void thread_priority_test(void) {
    RESULT res = process_create(&s_priority_test_high_process, false);
    kassert(res == RESULT_OK);
    s_priority_test_high_process->priority = PRIORITY_TEST_HIGH_PRIORITY;
    res = process_create(&s_priority_test_low_process, false);
    kassert(res == RESULT_OK);
    s_priority_test_low_process->priority = PRIORITY_TEST_LOW_PRIORITY;

    THREAD *high_thread = NULL;
    res = thread_create(
        &high_thread,
        s_priority_test_high_process,
        MULTITHREADING_TEST_STACK_SIZE,
        priority_test_worker,
        (void *)(uintptr_t)0);
    kassert(res == RESULT_OK);
    sched_queue(high_thread);

    THREAD *low_thread = NULL;
    res = thread_create(
        &low_thread,
        s_priority_test_low_process,
        MULTITHREADING_TEST_STACK_SIZE,
        priority_test_worker,
        (void *)(uintptr_t)1);
    kassert(res == RESULT_OK);
    sched_queue(low_thread);

    kprintf("[thread test] checking scheduler priorities for %d ticks\n", PRIORITY_TEST_DURATION_TICKS);
    uint64_t start_tick = ticktime_load();
    while (ticktime_load() - start_tick < PRIORITY_TEST_DURATION_TICKS) {
        hal_hlt();
    }
    __atomic_store_n(&s_priority_test_stop, 1, __ATOMIC_RELEASE);

    while (__atomic_load_n(&s_priority_test_finished_count, __ATOMIC_ACQUIRE) != 2) {
        hal_hlt();
    }

    long high_runs = __atomic_load_n(&s_priority_test_high_runs, __ATOMIC_RELAXED);
    long low_runs = __atomic_load_n(&s_priority_test_low_runs, __ATOMIC_RELAXED);
    kprintf("[thread test] priority 10 runs = %ld, priority 20 runs = %ld\n", high_runs, low_runs);
    kassert(0 < low_runs);
    kassert(low_runs < high_runs);
    kprintf("[thread test] PASS: higher-priority thread received more time slices\n");
}

static void mutex_try_lock_test(void) {
    kprintf("[thread test] checking mutex try-lock\n");

    kassert(mutex_try_lock(&s_multithreading_test_mutex));
    kassert(!mutex_try_lock(&s_multithreading_test_mutex));
    mutex_unlock(&s_multithreading_test_mutex);
    kassert(mutex_try_lock(&s_multithreading_test_mutex));
    mutex_unlock(&s_multithreading_test_mutex);

    kprintf("[thread test] PASS: mutex try-lock success, contention, and reacquire\n");
}

static _Atomic long s_mutex_try_lock_thread_attempted;
static _Atomic long s_mutex_try_lock_thread_retry_allowed;
static _Atomic long s_mutex_try_lock_thread_failed_as_expected;
static _Atomic long s_mutex_try_lock_thread_acquired_after_unlock;
static _Atomic long s_mutex_try_lock_thread_finished;

static void mutex_try_lock_worker(void *data) {
    (void)data;
    if (mutex_try_lock(&s_multithreading_test_mutex)) {
        mutex_unlock(&s_multithreading_test_mutex);
    } else {
        __atomic_store_n(&s_mutex_try_lock_thread_failed_as_expected, 1, __ATOMIC_RELEASE);
    }
    __atomic_store_n(&s_mutex_try_lock_thread_attempted, 1, __ATOMIC_RELEASE);

    while (!__atomic_load_n(&s_mutex_try_lock_thread_retry_allowed, __ATOMIC_ACQUIRE)) {
        hal_hlt();
    }

    if (mutex_try_lock(&s_multithreading_test_mutex)) {
        __atomic_store_n(&s_mutex_try_lock_thread_acquired_after_unlock, 1, __ATOMIC_RELEASE);
        mutex_unlock(&s_multithreading_test_mutex);
    }
    __atomic_store_n(&s_mutex_try_lock_thread_finished, 1, __ATOMIC_RELEASE);

    /* Thread exit/reaping is not implemented yet. */
    while (1) {
        hal_hlt();
    }
}

static void mutex_try_lock_thread_test(void) {
    kprintf("[thread test] checking cross-thread mutex try-lock\n");
    mutex_lock(&s_multithreading_test_mutex);

    THREAD *thread = NULL;
    RESULT res = thread_create(
        &thread,
        s_multithreading_test_process,
        MULTITHREADING_TEST_STACK_SIZE,
        mutex_try_lock_worker,
        NULL);
    kassert(res == RESULT_OK);
    sched_queue(thread);

    while (!__atomic_load_n(&s_mutex_try_lock_thread_attempted, __ATOMIC_ACQUIRE)) {
        hal_hlt();
    }
    kassert(__atomic_load_n(&s_mutex_try_lock_thread_failed_as_expected, __ATOMIC_ACQUIRE));
    mutex_unlock(&s_multithreading_test_mutex);
    __atomic_store_n(&s_mutex_try_lock_thread_retry_allowed, 1, __ATOMIC_RELEASE);

    while (!__atomic_load_n(&s_mutex_try_lock_thread_finished, __ATOMIC_ACQUIRE)) {
        hal_hlt();
    }
    kassert(__atomic_load_n(&s_mutex_try_lock_thread_acquired_after_unlock, __ATOMIC_ACQUIRE));
    kprintf("[thread test] PASS: try-lock fails while held and succeeds after unlock\n");
}

static MUTEX s_independent_mutex_a;
static MUTEX s_independent_mutex_b;
static _Atomic long s_independent_mutex_a_attempted;
static _Atomic long s_independent_mutex_a_acquired;
static _Atomic long s_independent_mutex_a_finished;
static _Atomic long s_independent_mutex_b_succeeded;
static _Atomic long s_independent_mutex_b_finished;

static void independent_mutex_a_worker(void *data) {
    (void)data;
    __atomic_store_n(&s_independent_mutex_a_attempted, 1, __ATOMIC_RELEASE);
    mutex_lock(&s_independent_mutex_a);
    __atomic_store_n(&s_independent_mutex_a_acquired, 1, __ATOMIC_RELEASE);
    mutex_unlock(&s_independent_mutex_a);
    __atomic_store_n(&s_independent_mutex_a_finished, 1, __ATOMIC_RELEASE);

    while (1) {
        hal_hlt();
    }
}

static void independent_mutex_b_worker(void *data) {
    (void)data;
    if (mutex_try_lock(&s_independent_mutex_b)) {
        __atomic_store_n(&s_independent_mutex_b_succeeded, 1, __ATOMIC_RELEASE);
        mutex_unlock(&s_independent_mutex_b);
    }
    __atomic_store_n(&s_independent_mutex_b_finished, 1, __ATOMIC_RELEASE);

    while (1) {
        hal_hlt();
    }
}

static void independent_mutex_test(void) {
    kprintf("[thread test] checking independent mutex progress\n");
    mutex_lock(&s_independent_mutex_a);

    THREAD *thread_a = NULL;
    RESULT res = thread_create(
        &thread_a,
        s_multithreading_test_process,
        MULTITHREADING_TEST_STACK_SIZE,
        independent_mutex_a_worker,
        NULL);
    kassert(res == RESULT_OK);
    sched_queue(thread_a);

    while (!__atomic_load_n(&s_independent_mutex_a_attempted, __ATOMIC_ACQUIRE)) {
        hal_hlt();
    }

    THREAD *thread_b = NULL;
    res = thread_create(
        &thread_b,
        s_multithreading_test_process,
        MULTITHREADING_TEST_STACK_SIZE,
        independent_mutex_b_worker,
        NULL);
    kassert(res == RESULT_OK);
    sched_queue(thread_b);

    while (!__atomic_load_n(&s_independent_mutex_b_finished, __ATOMIC_ACQUIRE)) {
        hal_hlt();
    }
    kassert(__atomic_load_n(&s_independent_mutex_b_succeeded, __ATOMIC_ACQUIRE));

    mutex_unlock(&s_independent_mutex_a);
    while (!__atomic_load_n(&s_independent_mutex_a_finished, __ATOMIC_ACQUIRE)) {
        hal_hlt();
    }
    kassert(__atomic_load_n(&s_independent_mutex_a_acquired, __ATOMIC_ACQUIRE));
    kprintf("[thread test] PASS: mutex B progresses while mutex A has a waiter\n");
}

#define ROUND_ROBIN_TEST_THREAD_COUNT 3
#define ROUND_ROBIN_TEST_PRIORITY 20
#define ROUND_ROBIN_TEST_DURATION_TICKS 60
#define ROUND_ROBIN_TEST_MAX_COUNT_DIFFERENCE 2

static PROCESS *s_round_robin_test_process;
static _Atomic long s_round_robin_test_ready_count;
static _Atomic long s_round_robin_test_start;
static _Atomic long s_round_robin_test_stop;
static _Atomic long s_round_robin_test_finished_count;
static _Atomic long s_round_robin_test_run_counts[ROUND_ROBIN_TEST_THREAD_COUNT];

static void round_robin_test_worker(void *data) {
    long worker_id = (long)(uintptr_t)data;
    __atomic_fetch_add(&s_round_robin_test_ready_count, 1, __ATOMIC_RELEASE);
    while (!__atomic_load_n(&s_round_robin_test_start, __ATOMIC_ACQUIRE)) {
        hal_hlt();
    }
    while (!__atomic_load_n(&s_round_robin_test_stop, __ATOMIC_ACQUIRE)) {
        __atomic_fetch_add(&s_round_robin_test_run_counts[worker_id], 1, __ATOMIC_RELAXED);
        hal_hlt();
    }
    __atomic_fetch_add(&s_round_robin_test_finished_count, 1, __ATOMIC_RELEASE);

    while (1) {
        hal_hlt();
    }
}

static void same_priority_round_robin_test(void) {
    RESULT res = process_create(&s_round_robin_test_process, false);
    kassert(res == RESULT_OK);
    s_round_robin_test_process->priority = ROUND_ROBIN_TEST_PRIORITY;

    for (long i = 0; i < ROUND_ROBIN_TEST_THREAD_COUNT; i++) {
        THREAD *thread = NULL;
        res = thread_create(
            &thread,
            s_round_robin_test_process,
            MULTITHREADING_TEST_STACK_SIZE,
            round_robin_test_worker,
            (void *)(uintptr_t)i);
        kassert(res == RESULT_OK);
        sched_queue(thread);
    }

    kprintf("[thread test] checking single-queue round-robin for %d ticks\n", ROUND_ROBIN_TEST_DURATION_TICKS);
    while (__atomic_load_n(&s_round_robin_test_ready_count, __ATOMIC_ACQUIRE) != ROUND_ROBIN_TEST_THREAD_COUNT) {
        hal_hlt();
    }
    uint64_t start_tick = ticktime_load();
    __atomic_store_n(&s_round_robin_test_start, 1, __ATOMIC_RELEASE);
    while (ticktime_load() - start_tick < ROUND_ROBIN_TEST_DURATION_TICKS) {
        hal_hlt();
    }
    __atomic_store_n(&s_round_robin_test_stop, 1, __ATOMIC_RELEASE);

    while (__atomic_load_n(&s_round_robin_test_finished_count, __ATOMIC_ACQUIRE) != ROUND_ROBIN_TEST_THREAD_COUNT) {
        hal_hlt();
    }

    long min_runs = __atomic_load_n(&s_round_robin_test_run_counts[0], __ATOMIC_RELAXED);
    long max_runs = min_runs;
    for (long i = 1; i < ROUND_ROBIN_TEST_THREAD_COUNT; i++) {
        long runs = __atomic_load_n(&s_round_robin_test_run_counts[i], __ATOMIC_RELAXED);
        if (runs < min_runs) {
            min_runs = runs;
        }
        if (max_runs < runs) {
            max_runs = runs;
        }
    }

    kprintf("[thread test] same-priority runs = %ld, %ld, %ld\n",
            __atomic_load_n(&s_round_robin_test_run_counts[0], __ATOMIC_RELAXED),
            __atomic_load_n(&s_round_robin_test_run_counts[1], __ATOMIC_RELAXED),
            __atomic_load_n(&s_round_robin_test_run_counts[2], __ATOMIC_RELAXED));
    kassert(0 < min_runs);
    kassert(max_runs - min_runs <= ROUND_ROBIN_TEST_MAX_COUNT_DIFFERENCE);
    kprintf("[thread test] PASS: single queue rotates among same-priority workers\n");
}

/*******************************************************************************
 * Multi-threaded mutex and scheduler stress test
 ******************************************************************************/
#define STRESS_TEST_THREAD_COUNT 8
#define STRESS_TEST_ITERATIONS 5000
#define STRESS_TEST_YIELD_INTERVAL 64
#define STRESS_TEST_TIMEOUT_TICKS 1200

static PROCESS *s_stress_test_process;
static MUTEX s_stress_test_mutex;
static long s_stress_test_shared_count;
static _Atomic long s_stress_test_ready_count;
static _Atomic long s_stress_test_start;
static _Atomic long s_stress_test_finished_count;
static _Atomic long s_stress_test_worker_iterations[STRESS_TEST_THREAD_COUNT];

static void stress_test_worker(void *data) {
    long worker_id = (long)(uintptr_t)data;
    __atomic_fetch_add(&s_stress_test_ready_count, 1, __ATOMIC_RELEASE);
    while (!__atomic_load_n(&s_stress_test_start, __ATOMIC_ACQUIRE)) {
        hal_hlt();
    }

    long completed_iterations = 0;
    for (long i = 0; i < STRESS_TEST_ITERATIONS; i++) {
        mutex_lock(&s_stress_test_mutex);
        s_stress_test_shared_count++;
        mutex_unlock(&s_stress_test_mutex);
        completed_iterations++;
        if ((i + 1) % STRESS_TEST_YIELD_INTERVAL == 0) {
            hal_hlt();
        }
    }

    __atomic_store_n(&s_stress_test_worker_iterations[worker_id], completed_iterations, __ATOMIC_RELEASE);
    __atomic_fetch_add(&s_stress_test_finished_count, 1, __ATOMIC_RELEASE);
    while (1) {
        hal_hlt();
    }
}

static void multithreading_stress_test(void) {
    RESULT res = process_create(&s_stress_test_process, false);
    kassert(res == RESULT_OK);
    s_stress_test_process->priority = 20;

    for (long i = 0; i < STRESS_TEST_THREAD_COUNT; i++) {
        THREAD *thread = NULL;
        res = thread_create(
            &thread,
            s_stress_test_process,
            MULTITHREADING_TEST_STACK_SIZE,
            stress_test_worker,
            (void *)(uintptr_t)i);
        kassert(res == RESULT_OK);
        sched_queue(thread);
    }

    kprintf("[thread test] starting %d-worker mutex stress test\n", STRESS_TEST_THREAD_COUNT);
    uint64_t wait_start_tick = ticktime_load();
    while (__atomic_load_n(&s_stress_test_ready_count, __ATOMIC_ACQUIRE) != STRESS_TEST_THREAD_COUNT &&
           ticktime_load() - wait_start_tick < STRESS_TEST_TIMEOUT_TICKS) {
        hal_hlt();
    }
    kassert(__atomic_load_n(&s_stress_test_ready_count, __ATOMIC_ACQUIRE) == STRESS_TEST_THREAD_COUNT);

    __atomic_store_n(&s_stress_test_start, 1, __ATOMIC_RELEASE);
    wait_start_tick = ticktime_load();
    while (__atomic_load_n(&s_stress_test_finished_count, __ATOMIC_ACQUIRE) != STRESS_TEST_THREAD_COUNT &&
           ticktime_load() - wait_start_tick < STRESS_TEST_TIMEOUT_TICKS) {
        hal_hlt();
    }
    kassert(__atomic_load_n(&s_stress_test_finished_count, __ATOMIC_ACQUIRE) == STRESS_TEST_THREAD_COUNT);

    for (long i = 0; i < STRESS_TEST_THREAD_COUNT; i++) {
        kassert(__atomic_load_n(&s_stress_test_worker_iterations[i], __ATOMIC_ACQUIRE) == STRESS_TEST_ITERATIONS);
    }
    long expected_count = STRESS_TEST_THREAD_COUNT * STRESS_TEST_ITERATIONS;
    kassert(s_stress_test_shared_count == expected_count);
    kprintf("[thread test] PASS: %d workers, %ld protected updates\n", STRESS_TEST_THREAD_COUNT, s_stress_test_shared_count);
}

/*******************************************************************************
 * User-mode process and thread test
 *
 * Each process gets its own code and shared-data pages. Its two ring-3 threads
 * use a small user-space spinlock while updating shared state, and check their
 * user stack plus callee-saved registers across timer preemption.
 ******************************************************************************/
#define USER_MODE_TEST_PROCESS_COUNT 2
#define USER_MODE_TEST_THREAD_COUNT 2
#define USER_MODE_TEST_CODE_STRIDE 192
#define USER_MODE_TEST_DURATION_TICKS 300
#define USER_MODE_TEST_TIMEOUT_TICKS 1200

typedef struct {
    volatile uint32_t stop;
    volatile uint32_t lock;
    volatile uint32_t shared_count;
    volatile uint32_t done[USER_MODE_TEST_THREAD_COUNT];
    volatile uint32_t errors[USER_MODE_TEST_THREAD_COUNT];
    volatile uint32_t worker_iterations[USER_MODE_TEST_THREAD_COUNT];
} USER_MODE_TEST_STATE;

typedef struct {
    PROCESS *process;
    VMM_OBJECT *code_object;
    VMM_OBJECT *state_object;
} USER_MODE_TEST_IMAGE;

typedef struct {
    uint32_t shared_count;
    uint32_t done[USER_MODE_TEST_THREAD_COUNT];
    uint32_t errors[USER_MODE_TEST_THREAD_COUNT];
    uint32_t worker_iterations[USER_MODE_TEST_THREAD_COUNT];
} USER_MODE_TEST_SNAPSHOT;

static long user_mode_emit8(uint8_t *code, long offset, uint8_t value) {
    code[offset] = value;
    return offset + 1;
}

static long user_mode_emit32(uint8_t *code, long offset, uint32_t value) {
    kmemcpy(&code[offset], &value, sizeof(value));
    return offset + sizeof(value);
}

static long user_mode_emit_branch(uint8_t *code, long *offset, uint8_t opcode) {
    *offset = user_mode_emit8(code, *offset, opcode);
    long displacement_offset = *offset;
    *offset = user_mode_emit8(code, *offset, 0);
    return displacement_offset;
}

static void user_mode_patch_branch(uint8_t *code, long displacement_offset, long target_offset) {
    long displacement = target_offset - (displacement_offset + 1);
    kassert(-128 <= displacement && displacement <= 127);
    code[displacement_offset] = (uint8_t)(int8_t)displacement;
}

static long user_mode_emit_store_imm32(uint8_t *code, long offset, uint32_t address, uint32_t value) {
    offset = user_mode_emit8(code, offset, 0xc7); /* MOV dword ptr [disp32], imm32 */
    offset = user_mode_emit8(code, offset, 0x05);
    offset = user_mode_emit32(code, offset, address);
    return user_mode_emit32(code, offset, value);
}

static long user_mode_emit_inc_mem32(uint8_t *code, long offset, uint32_t address) {
    offset = user_mode_emit8(code, offset, 0xff); /* INC dword ptr [disp32] */
    offset = user_mode_emit8(code, offset, 0x05);
    return user_mode_emit32(code, offset, address);
}

static long user_mode_emit_cmp_reg_imm32(uint8_t *code, long offset, uint8_t modrm, uint32_t value) {
    offset = user_mode_emit8(code, offset, 0x81); /* CMP r32, imm32 */
    offset = user_mode_emit8(code, offset, modrm);
    return user_mode_emit32(code, offset, value);
}

static long user_mode_build_thread_code(
    uint8_t *code,
    USER_MODE_TEST_STATE *state,
    long process_id,
    long thread_id) {
    uint32_t stack_canary = 0x51ac0000u | ((uint32_t)process_id << 8) | (uint32_t)thread_id;
    uint32_t reg_ebx = 0xb00b0000u | ((uint32_t)process_id << 8) | (uint32_t)thread_id;
    uint32_t reg_esi = 0x51e50000u | ((uint32_t)process_id << 8) | (uint32_t)thread_id;
    uint32_t reg_edi = 0xd1d10000u | ((uint32_t)process_id << 8) | (uint32_t)thread_id;
    uint32_t reg_ebp = 0xeb900000u | ((uint32_t)process_id << 8) | (uint32_t)thread_id;

    uint8_t imm_code[USER_MODE_TEST_CODE_STRIDE];
    long offset = 0;
    long error_branches[5];

    /* Keep a per-thread canary on the user stack. */
    offset = user_mode_emit8(imm_code, offset, 0x68); /* PUSH imm32 */
    offset = user_mode_emit32(imm_code, offset, stack_canary);
    offset = user_mode_emit8(imm_code, offset, 0xbb); /* MOV EBX, imm32 */
    offset = user_mode_emit32(imm_code, offset, reg_ebx);
    offset = user_mode_emit8(imm_code, offset, 0xbe); /* MOV ESI, imm32 */
    offset = user_mode_emit32(imm_code, offset, reg_esi);
    offset = user_mode_emit8(imm_code, offset, 0xbf); /* MOV EDI, imm32 */
    offset = user_mode_emit32(imm_code, offset, reg_edi);
    offset = user_mode_emit8(imm_code, offset, 0xbd); /* MOV EBP, imm32 */
    offset = user_mode_emit32(imm_code, offset, reg_ebp);

    long loop_offset = offset;
    offset = user_mode_emit8(imm_code, offset, 0x83); /* CMP dword ptr [stop], 0 */
    offset = user_mode_emit8(imm_code, offset, 0x3d);
    offset = user_mode_emit32(imm_code, offset, (uint32_t)(uintptr_t)&state->stop);
    offset = user_mode_emit8(imm_code, offset, 0x00);
    long done_branch = user_mode_emit_branch(imm_code, &offset, 0x75); /* JNZ done */

    offset = user_mode_emit8(imm_code, offset, 0x81); /* CMP dword ptr [ESP], canary */
    offset = user_mode_emit8(imm_code, offset, 0x3c);
    offset = user_mode_emit8(imm_code, offset, 0x24);
    offset = user_mode_emit32(imm_code, offset, stack_canary);
    error_branches[0] = user_mode_emit_branch(imm_code, &offset, 0x75);

    offset = user_mode_emit_cmp_reg_imm32(imm_code, offset, 0xfb, reg_ebx);
    error_branches[1] = user_mode_emit_branch(imm_code, &offset, 0x75);
    offset = user_mode_emit_cmp_reg_imm32(imm_code, offset, 0xfe, reg_esi);
    error_branches[2] = user_mode_emit_branch(imm_code, &offset, 0x75);
    offset = user_mode_emit_cmp_reg_imm32(imm_code, offset, 0xff, reg_edi);
    error_branches[3] = user_mode_emit_branch(imm_code, &offset, 0x75);
    offset = user_mode_emit_cmp_reg_imm32(imm_code, offset, 0xfd, reg_ebp);
    error_branches[4] = user_mode_emit_branch(imm_code, &offset, 0x75);

    offset = user_mode_emit8(imm_code, offset, 0xb8); /* MOV EAX, 1 */
    offset = user_mode_emit32(imm_code, offset, 1);
    long xchg_offset = offset;
    offset = user_mode_emit8(imm_code, offset, 0x87); /* XCHG [lock], EAX (implicitly locked) */
    offset = user_mode_emit8(imm_code, offset, 0x05);
    offset = user_mode_emit32(imm_code, offset, (uint32_t)(uintptr_t)&state->lock);
    offset = user_mode_emit8(imm_code, offset, 0x85); /* TEST EAX, EAX */
    offset = user_mode_emit8(imm_code, offset, 0xc0);
    long retry_branch = user_mode_emit_branch(imm_code, &offset, 0x75); /* JNZ retry XCHG */

    offset = user_mode_emit_inc_mem32(imm_code, offset, (uint32_t)(uintptr_t)&state->shared_count);
    offset = user_mode_emit_store_imm32(imm_code, offset, (uint32_t)(uintptr_t)&state->lock, 0);
    offset = user_mode_emit_inc_mem32(imm_code, offset, (uint32_t)(uintptr_t)&state->worker_iterations[thread_id]);
    long loop_branch = user_mode_emit_branch(imm_code, &offset, 0xeb); /* JMP loop */

    long done_offset = offset;
    offset = user_mode_emit_store_imm32(imm_code, offset, (uint32_t)(uintptr_t)&state->done[thread_id], 1);
    offset = user_mode_emit8(imm_code, offset, 0xeb);
    offset = user_mode_emit8(imm_code, offset, 0xfe);

    long error_offset = offset;
    offset = user_mode_emit_store_imm32(imm_code, offset, (uint32_t)(uintptr_t)&state->errors[thread_id], 1);
    offset = user_mode_emit_store_imm32(imm_code, offset, (uint32_t)(uintptr_t)&state->done[thread_id], 1);
    offset = user_mode_emit8(imm_code, offset, 0xeb);
    offset = user_mode_emit8(imm_code, offset, 0xfe);

    user_mode_patch_branch(imm_code, done_branch, done_offset);
    for (long i = 0; i < 5; i++) {
        user_mode_patch_branch(imm_code, error_branches[i], error_offset);
    }
    user_mode_patch_branch(imm_code, retry_branch, xchg_offset);
    user_mode_patch_branch(imm_code, loop_branch, loop_offset);
    kassert(offset <= USER_MODE_TEST_CODE_STRIDE);
    kmemcpy(code, imm_code, offset);
    return offset;
}

static void user_mode_initialize_image(USER_MODE_TEST_IMAGE *image, long process_id) {
    bool irq_was_enabled = hal_is_irq_enabled();
    hal_cli();
    vmm_switch_to_user_addrspace(image->process->addrspace);

    USER_MODE_TEST_STATE *state = image->state_object->base;
    kmemset(state, 0, sizeof(*state));
    for (long thread_id = 0; thread_id < USER_MODE_TEST_THREAD_COUNT; thread_id++) {
        uint8_t *entry = (uint8_t *)image->code_object->base + (thread_id * USER_MODE_TEST_CODE_STRIDE);
        user_mode_build_thread_code(entry, state, process_id, thread_id);
    }

    vmm_switch_to_user_addrspace(vmm_kernel_addrspace());
    if (irq_was_enabled) {
        hal_sti();
    }
}

static RESULT user_mode_create_thread(USER_MODE_TEST_IMAGE *image, long thread_id) {
    void *entry_address = (uint8_t *)image->code_object->base + (thread_id * USER_MODE_TEST_CODE_STRIDE);
    union {
        void *object_pointer;
        void (*function_pointer)(void *);
    } entry;
    entry.object_pointer = entry_address;

    THREAD *thread = NULL;
    vmm_switch_to_user_addrspace(image->process->addrspace);
    RESULT res = thread_create(
        &thread,
        image->process,
        MULTITHREADING_TEST_STACK_SIZE,
        entry.function_pointer,
        NULL);
    vmm_switch_to_user_addrspace(vmm_kernel_addrspace());
    if (res == RESULT_OK) {
        sched_queue(thread);
    }
    return res;
}

static void user_mode_set_stop(USER_MODE_TEST_IMAGE *image) {
    bool irq_was_enabled = hal_is_irq_enabled();
    hal_cli();
    vmm_switch_to_user_addrspace(image->process->addrspace);
    USER_MODE_TEST_STATE *state = image->state_object->base;
    state->stop = 1;
    vmm_switch_to_user_addrspace(vmm_kernel_addrspace());
    if (irq_was_enabled) {
        hal_sti();
    }
}

static USER_MODE_TEST_SNAPSHOT user_mode_read_snapshot(USER_MODE_TEST_IMAGE *image) {
    bool irq_was_enabled = hal_is_irq_enabled();
    hal_cli();
    vmm_switch_to_user_addrspace(image->process->addrspace);
    USER_MODE_TEST_STATE *state = image->state_object->base;
    USER_MODE_TEST_SNAPSHOT snapshot = {
        .shared_count = state->shared_count,
        .done = {state->done[0], state->done[1]},
        .errors = {state->errors[0], state->errors[1]},
        .worker_iterations = {state->worker_iterations[0], state->worker_iterations[1]},
    };
    vmm_switch_to_user_addrspace(vmm_kernel_addrspace());
    if (irq_was_enabled) {
        hal_sti();
    }
    return snapshot;
}

static void user_mode_multithreading_test(void) {
    USER_MODE_TEST_IMAGE images[USER_MODE_TEST_PROCESS_COUNT] = {0};
    long priorities[USER_MODE_TEST_PROCESS_COUNT] = {10, 20};
    for (long process_id = 0; process_id < USER_MODE_TEST_PROCESS_COUNT; process_id++) {
        RESULT res = process_create(&images[process_id].process, true);
        kassert(res == RESULT_OK);
        images[process_id].process->priority = priorities[process_id];
        res = vmm_alloc(
            &images[process_id].code_object,
            images[process_id].process->addrspace,
            hal_mmu_page_size,
            VMM_MAP_FLAG_WRITE);
        kassert(res == RESULT_OK);
        res = vmm_alloc(
            &images[process_id].state_object,
            images[process_id].process->addrspace,
            hal_mmu_page_size,
            VMM_MAP_FLAG_WRITE);
        kassert(res == RESULT_OK);
        user_mode_initialize_image(&images[process_id], process_id);
    }

    kprintf("[user thread test] starting two ring-3 processes with two threads each\n");
    bool irq_was_enabled = hal_is_irq_enabled();
    hal_cli();
    for (long process_id = 0; process_id < USER_MODE_TEST_PROCESS_COUNT; process_id++) {
        for (long thread_id = 0; thread_id < USER_MODE_TEST_THREAD_COUNT; thread_id++) {
            RESULT res = user_mode_create_thread(&images[process_id], thread_id);
            kassert(res == RESULT_OK);
        }
    }
    uint64_t start_tick = ticktime_load();
    if (irq_was_enabled) {
        hal_sti();
    }

    while (ticktime_load() - start_tick < USER_MODE_TEST_DURATION_TICKS) {
        hal_hlt();
    }
    user_mode_set_stop(&images[0]);
    user_mode_set_stop(&images[1]);

    uint64_t wait_start_tick = ticktime_load();
    USER_MODE_TEST_SNAPSHOT snapshots[USER_MODE_TEST_PROCESS_COUNT];
    while (1) {
        bool all_done = true;
        for (long process_id = 0; process_id < USER_MODE_TEST_PROCESS_COUNT; process_id++) {
            snapshots[process_id] = user_mode_read_snapshot(&images[process_id]);
            for (long thread_id = 0; thread_id < USER_MODE_TEST_THREAD_COUNT; thread_id++) {
                all_done = all_done && snapshots[process_id].done[thread_id] != 0;
            }
        }
        if (all_done || ticktime_load() - wait_start_tick >= USER_MODE_TEST_TIMEOUT_TICKS) {
            break;
        }
        hal_hlt();
    }

    for (long process_id = 0; process_id < USER_MODE_TEST_PROCESS_COUNT; process_id++) {
        uint32_t iteration_sum = 0;
        for (long thread_id = 0; thread_id < USER_MODE_TEST_THREAD_COUNT; thread_id++) {
            kassert(snapshots[process_id].done[thread_id] != 0);
            kassert(snapshots[process_id].errors[thread_id] == 0);
            iteration_sum += snapshots[process_id].worker_iterations[thread_id];
        }
        kassert(snapshots[process_id].shared_count == iteration_sum);
        kassert(0 < snapshots[process_id].shared_count);
    }
    kprintf(
        "[user thread test] priority 10 updates = %lu, priority 20 updates = %lu\n",
        (unsigned long)snapshots[0].shared_count,
        (unsigned long)snapshots[1].shared_count);
    kassert(snapshots[1].shared_count < snapshots[0].shared_count);
    kprintf("[user thread test] PASS: process isolation, shared user data, locks, registers, and stacks\n");
}

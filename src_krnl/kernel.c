// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include <kernel/core.h>
#include <kernel/diagsh.h>
#include <kernel/elfload.h>
#include <kernel/hal.h>
#include <kernel/heap.h>
#include <kernel/mem/pmm.h>
#include <kernel/mem/vmm.h>
#include <kernel/msg.h>
#include <kernel/result.h>
#include <kernel/syscall.h>
#include <kernel/tasks/process.h>
#include <kernel/tasks/sched.h>
#include <kernel/tasks/thread.h>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/base.h>

static MSG msg = {.prefix_ = "kernel"};

extern const unsigned char _binary_yjkos_sys_start;
extern const unsigned char _binary_yjkos_sys_end;
extern const unsigned char __yjkos_init_phys_begin__;
extern const unsigned char __yjkos_init_phys_end__;

// for printf
void _putchar(char ch) {
    hal_console_write(ch);
}

void kmain(void) {
    msg("This kernel image has been built at %s %s.", __DATE__, __TIME__);
    RESULT res = heap_expand();
    if (res != RESULT_OK) {
        msg("Warning: Unable to expand heap (Error %08lx)", (long)res);
    }
    syscall_init();
    sched_init_initial_process();

    PROCESS *user_proc = NULL;
    res = process_create(&user_proc, true);
    if (res != RESULT_OK) {
        msg("Unable to create init process (error %08lx: %s)", (long)res, strerror(res));
        halt_cpu();
    }
    long program_len = (long)((uintptr_t)&_binary_yjkos_sys_end - (uintptr_t)&_binary_yjkos_sys_start);
    void *entrypoint = NULL;
    res = elfload(&entrypoint, &_binary_yjkos_sys_start, program_len, user_proc->addrspace);
    if (res != RESULT_OK) {
        msg("Unable to load init program: (error %08lx: %s)", (long)res, strerror(res));
        process_release_ref(user_proc);
        halt_cpu();
    }
    uintptr_t init_phys_begin = (uintptr_t)&__yjkos_init_phys_begin__;
    uintptr_t init_phys_end = (uintptr_t)&__yjkos_init_phys_end__;
    long init_page_count = (long)((init_phys_end - init_phys_begin) / hal_mmu_page_size);
    res = pmm_register_phys_range((PHYS_PTR){.phys_addr = init_phys_begin}, init_page_count);
    if (res != RESULT_OK) {
        msg("Unable to reclaim init image memory (error %08lx: %s)", (long)res, strerror(res));
    }
    THREAD *user_thrd = NULL;
    res = thread_create(&user_thrd, user_proc, 1024 * 1024, (void (*)(void *))(uintptr_t)entrypoint, NULL);
    if (res != RESULT_OK) {
        msg("Unable to create init thread: (error %08lx: %s)", (long)res, strerror(res));
        halt_cpu();
    }
    sched_enqueue_thread(user_thrd);
    process_release_ref(user_proc);
    user_proc = NULL;

    printf("\n\n");
    dsh_run();
}

// uptime ======================================================================
static volatile uint64_t s_uptime_ms;

uint64_t get_uptime_ms(void) {
    enter_critical_section();
    uint64_t res = s_uptime_ms;
    leave_critical_section();
    return res;
}
void increment_uptime_ms(void) {
    enter_critical_section();
    s_uptime_ms++;
    leave_critical_section();
}

// halt_cpu() =======================================================================
void halt_cpu(void) {
    hal_cpu_cli();
    while (1) {
        hal_cpu_hlt();
    }
}

// panic() =====================================================================

void panic(char const *m) {
    hal_cpu_cli();
    msg("whoops - system panic!()ed");
    msg("> %s\n", m);
    hal_stacktrace_for_current();
    msg("System halted. Please restart the system.");
    halt_cpu();
}

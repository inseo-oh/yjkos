/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <kernel/core.hh>
#include <kernel/diagsh.hh>
#include <kernel/elfload.hh>
#include <kernel/hal.hh>
#include <kernel/heap.hh>
#include <kernel/mem/vmm.hh>
#include <kernel/msg.hh>
#include <kernel/result.hh>
#include <kernel/syscall.hh>
#include <kernel/tasks/process.hh>
#include <kernel/tasks/sched.hh>
#include <kernel/tasks/thread.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.hh>
#include <toolbox/base.hh>

static krnl::MSG msg("kernel");

extern "C" const unsigned char _binary_yjkos_sys_start[];
extern "C" const unsigned char _binary_yjkos_sys_end[];

/* for tb_printf */
void _putchar(char character) {
    krnl::hal::console_write(character);
}

void krnl::kmain(void) {
    msg("This kernel image has been built at %s %s.", __DATE__, __TIME__);
    msg("Expanding heap...");
    krnl::RESULT res = krnl::heap_expand();
    if (res != krnl::RESULT_OK) {
        msg("Warning: Unable to expand heap: ERROR %08lx", (long)res);
    }
    msg("Initializing syscalls...");
    krnl::syscall_init();
    msg("Initializing initial process...");
    krnl::sched::init_initial_process();

    msg("Starting init...");
    PROCESS *user_proc;
    msg("> Creating init process...");
    res = krnl::process::create(&user_proc, true);
    tb_assert(res == krnl::RESULT_OK);
    long program_len = _binary_yjkos_sys_end - _binary_yjkos_sys_start;
    void *entrypoint;
    msg("> Loading init program (%ld bytes)...", program_len);
    res = krnl::elfload(&entrypoint, _binary_yjkos_sys_start, program_len, user_proc->addrspace);
    tb_assert(res == krnl::RESULT_OK);
    msg("> Creating init thread...");
    THREAD *user_thrd;
    res = krnl::thread::create(&user_thrd, user_proc, 1024 * 1024, (void (*)(void *))(uintptr_t)entrypoint, NULL);
    tb_assert(res == krnl::RESULT_OK);
    msg("> Launching init...");
    krnl::sched::queue(user_thrd);

    tb_printf("\n\n");
    krnl::dsh::run();
}

/* ticktime *******************************************************************/
static volatile uint64_t s_ticktime;

uint64_t krnl::load_ticktime(void) {
    enter_critical_section();
    uint64_t res = s_ticktime;
    leave_critical_section();
    return res;
}
void krnl::increment_ticktime(void) {
    enter_critical_section();
    s_ticktime++;
    leave_critical_section();
}

/* krnl::halt_cpu() **********************************************************************/
void krnl::halt_cpu(void) {
    krnl::hal::cpu_cli();
    while (1) {
        krnl::hal::cpu_hlt();
    }
}

/* krnl::panic() ********************************************************************/

void krnl::panic(char const *m) {
    krnl::hal::cpu_cli();
    msg("whoops - system krnl::panic!()ed");
    msg("> %s\n", m);
    krnl::hal::stacktrace_for_current();
    msg("System halted. Please restart the system.");
    krnl::halt_cpu();
}

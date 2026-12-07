/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <kernel/diagsh.hh>
#include <kernel/core.hh>
#include <kernel/elfload.hh>
#include <kernel/hal.hh>
#include <kernel/heap.hh>
#include <kernel/result.hh>
#include <kernel/syscall.hh>
#include <kernel/mem/vmm.hh>
#include <kernel/tasks/process.hh>
#include <kernel/tasks/sched.hh>
#include <kernel/tasks/thread.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.hh>
#include <toolbox/base.hh>

extern "C" const unsigned char _binary_yjkos_sys_start[];
extern "C" const unsigned char _binary_yjkos_sys_end[];

/* for tb_printf */
void _putchar(char character) {
    krnl::hal::console_write(character);
}

void krnl::kmain(void) {
    tb_printf("This kernel image has been built at %s %s.\n", __DATE__, __TIME__);
    krnl::RESULT res = krnl::heap_expand();
    if (res != krnl::RESULT_OK) {
        tb_printf("Warning: Unable to expand heap: ERROR %08lx", (long)res);
    }
    krnl::syscall_init();
    krnl::sched::init_initial_process();

    PROCESS *user_proc;
    res = krnl::process::create(&user_proc, true);
    tb_assert(res == krnl::RESULT_OK);
    long program_len = _binary_yjkos_sys_end - _binary_yjkos_sys_start;
    void *entrypoint;
    tb_printf("Loading initial user program (%ld bytes)...\n", program_len);
    res = krnl::elfload(&entrypoint, _binary_yjkos_sys_start, program_len, user_proc->addrspace);
    tb_assert(res == krnl::RESULT_OK);
    THREAD *user_thrd;
    res = krnl::thread::create(&user_thrd, user_proc, 1024 * 1024, (void (*)(void *))(uintptr_t)entrypoint, NULL);
    tb_assert(res == krnl::RESULT_OK);
    krnl::sched::queue(user_thrd);

    tb_printf("Welcome to YJKernel\n");
    krnl::dsh::run();
}

char const *krnl::strerror(krnl::RESULT result) {
    switch (result) {
    case krnl::RESULT_OK:
        return "Operation completed successfully";
    case krnl::RESULT_ERR_TIMEOUT:
        return "Operation timed out";
    case krnl::RESULT_ERR_IO:
        return "An input or output operation failed";
    case krnl::RESULT_ERR_NON_PRESENT_PAGE:
        return "The requested memory page is not present";
    case krnl::RESULT_ERR_ACCESS_VIOLATION:
        return "The requested access was denied";
    case krnl::RESULT_ERR_NOT_ENOUGH_MEMORY:
        return "Insufficient memory is available";
    case krnl::RESULT_ERR_INVALID_EXECUTABLE:
        return "The executable image is invalid";
    case krnl::RESULT_ERR_ILLEGAL_POINTER:
        return "The pointer value is invalid";
    case krnl::RESULT_EOF:
        return "End of input or data was reached";
    case krnl::RESULT_ERR_DSH_INVALID_NAME_OR_ARGS:
        return "The command name or its operands are not recognized";
    case krnl::RESULT_ERR_DSH_AMBIGUOUS_COMMAND:
        return "The command name or an operand is ambiguous";
    }
    return "Unrecognized error code";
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

void krnl::panic(char const *msg) {
    krnl::hal::cpu_cli();
    tb_printf("\n");
    tb_printf("\n");
    tb_printf("whoops - system krnl::panic!()ed\n");
    tb_printf("> %s\n", msg);
    krnl::hal::stacktrace_for_current();
    tb_printf("\n");
    tb_printf("System halted. Please restart the system.\n");
    tb_printf("\n");
    krnl::halt_cpu();
}

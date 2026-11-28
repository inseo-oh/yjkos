/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <kernel/diagshell.h>
#include <kernel/hal.h>
#include <kernel/kernel.h>
#include <kernel/mem.h>
#include <kernel/tasks.h>
#include <stdint.h>
#include <toolbox.h>

static void multithreading_test(void);
static void thread_context_switch_test(void);
static void thread_priority_test(void);
static void mutex_try_lock_test(void);
static void mutex_try_lock_thread_test(void);
static void independent_mutex_test(void);
static void same_priority_round_robin_test(void);
static void multithreading_stress_test(void);
static void user_mode_multithreading_test(void);

/* for tb_printf */
void _putchar(char character) {
    hal_console_write(character);
}

void kmain(void) {
    tb_printf("This kernel image has been built at %s %s.\n", __DATE__, __TIME__);
    RESULT res = kmalloc_expand_heap();
    if (res != RESULT_OK) {
        tb_printf("Warning: Unable to expand heap: ERROR %08lx", (long)res);
    }
    syscall_init();
    sched_init_initial_process();

    PROCESS *user_proc;
    res = process_create(&user_proc, true);
    tb_assert(res == RESULT_OK);
    extern const unsigned char _binary_yjkos_sys_start[];
    extern const unsigned char _binary_yjkos_sys_end[];
    long program_len = _binary_yjkos_sys_end - _binary_yjkos_sys_start;
    void *entrypoint;
    res = elfloader(&entrypoint, _binary_yjkos_sys_start, program_len, user_proc->addrspace);
    tb_assert(res == RESULT_OK);
    THREAD *user_thrd;
    res = thread_create(&user_thrd, user_proc, 1024 * 1024, (void (*)(void *))(uintptr_t)entrypoint, NULL);
    tb_assert(res == RESULT_OK);
    sched_queue(user_thrd);

    tb_printf("Welcome to YJKernel\n");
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

/* panic() ********************************************************************/

void panic(char const *msg) {
    hal_cli();
    tb_printf("\n");
    tb_printf("\n");
    tb_printf("whoops - system panic!()ed\n");
    tb_printf("> %s\n", msg);
    hal_stacktrace_for_current();
    tb_printf("\n");
    tb_printf("System halted. Please restart the system.\n");
    tb_printf("\n");
    hcf();
}

/* pstring ********************************************************************/
void pmemcpy_in(void *dest, PHYS_PTR src, long len, bool cache_inhibit) {
    enter_critical_section();
    PHYS_PTR src_page = {tb_align_down(src.addr, hal_mmu_page_size)};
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
        tb_memcpy(dest_byte, (char *)hal_mmu_scratch_map_base() + offset, copy_len);
    }
    leave_critical_section();
}
void pmemcpy_out(PHYS_PTR dest, void const *src, long len, bool cache_inhibit) {
    enter_critical_section();
    PHYS_PTR dest_page = {tb_align_down(dest.addr, hal_mmu_page_size)};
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
        tb_memcpy((char *)hal_mmu_scratch_map_base() + offset, src_byte, copy_len);
    }
    leave_critical_section();
}
void pmemset(PHYS_PTR dest, int byte, long len, bool cache_inhibit) {
    enter_critical_section();
    PHYS_PTR dest_page = {tb_align_down(dest.addr, hal_mmu_page_size)};
    long offset = dest.addr - dest_page.addr;
    long copy_len;
    for (long i = 0; i < len; dest_page.addr += hal_mmu_page_size, i += copy_len, offset = 0) {
        long max_len = hal_mmu_page_size - offset;
        copy_len = len - i;
        if (max_len < copy_len) {
            copy_len = max_len;
        }
        hal_mmu_scratch_map(dest_page, cache_inhibit);
        tb_memset((char *)hal_mmu_scratch_map_base() + offset, byte, copy_len);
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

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

void kmain(void) {
    kprintf("This kernel image has been built at %s %s.\n", __DATE__, __TIME__);
    RESULT res = kmalloc_expand_heap();
    if (res != RESULT_OK) {
        kprintf("Warning: Unable to expand heap: ERROR %08lx", (long)res);
    }
    syscall_init();
    sched_init_initial_process();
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

/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <kernel/diagsh.hh>
#include <kernel/hal.hh>
#include <kernel/kernel.hh>
#include <kernel/mem.hh>
#include <kernel/tasks.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox.hh>

extern "C" const unsigned char _binary_yjkos_sys_start[];
extern "C" const unsigned char _binary_yjkos_sys_end[];

/* for tb_printf */
void _putchar(char character) {
    krnl::hal::console::write(character);
}

void krnl::kmain(void) {
    tb_printf("This kernel image has been built at %s %s.\n", __DATE__, __TIME__);
    krnl::RESULT res = krnl::expand();
    if (res != krnl::RESULT_OK) {
        tb_printf("Warning: Unable to expand heap: ERROR %08lx", (long)res);
    }
    tb_printf("Initializing syscalls...\n");
    krnl::syscall_init();
    tb_printf("Initializing scheduler...\n");
    krnl::sched::init_initial_process();

    PROCESS *user_proc;
    tb_printf("Creating initial user process...\n");
    res = krnl::process::create(&user_proc, true);
    tb_assert(res == krnl::RESULT_OK);
    long program_len = _binary_yjkos_sys_end - _binary_yjkos_sys_start;
    void *entrypoint;
    tb_printf("Loading initial user program (%ld bytes)...\n", program_len);
    res = krnl::load(&entrypoint, _binary_yjkos_sys_start, program_len, user_proc->addrspace);
    tb_assert(res == krnl::RESULT_OK);
    THREAD *user_thrd;
    tb_printf("Creating initial user thread...\n");
    res = krnl::thread::create(&user_thrd, user_proc, 1024 * 1024, (void (*)(void *))(uintptr_t)entrypoint, NULL);
    tb_assert(res == krnl::RESULT_OK);
    tb_printf("Queuing initial user thread...\n");
    krnl::sched::queue(user_thrd);
    tb_printf("Initial user thread queued.\n");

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

uint64_t krnl::load(void) {
    enter_critical_section();
    uint64_t res = s_ticktime;
    leave_critical_section();
    return res;
}
void krnl::increment(void) {
    enter_critical_section();
    s_ticktime++;
    leave_critical_section();
}

/* krnl::halt_cpu() **********************************************************************/
void krnl::halt_cpu(void) {
    krnl::hal::cpu::cli();
    while (1) {
        krnl::hal::cpu::hlt();
    }
}

/* krnl::panic() ********************************************************************/

void krnl::panic(char const *msg) {
    krnl::hal::cpu::cli();
    tb_printf("\n");
    tb_printf("\n");
    tb_printf("whoops - system krnl::panic!()ed\n");
    tb_printf("> %s\n", msg);
    krnl::hal::stacktrace::for_current();
    tb_printf("\n");
    tb_printf("System halted. Please restart the system.\n");
    tb_printf("\n");
    krnl::halt_cpu();
}

/* pstring ********************************************************************/
void krnl::copy_in(void *dest, krnl::PHYS_PTR src, long len) {
    enter_critical_section();
    krnl::PHYS_PTR src_page = tb::util::align_down(src.addr, krnl::hal::mmu::page_size);
    long offset = src.addr - src_page.addr;
    uint8_t *dest_byte = static_cast<uint8_t *>(dest);
    long copy_len;
    for (long i = 0; i < len; dest_byte += copy_len, src_page.addr += krnl::hal::mmu::page_size, i += copy_len, offset = 0) {
        copy_len = len - i;
        long max_len = krnl::hal::mmu::page_size - offset;
        if (max_len < copy_len) {
            copy_len = max_len;
        }
        krnl::hal::mmu::scratch_map(src_page);
        tb::memory::copy(dest_byte, (char *)krnl::hal::mmu::scratch_map_base() + offset, copy_len);
    }
    leave_critical_section();
}
void krnl::copy_out(krnl::PHYS_PTR dest, void const *src, long len) {
    enter_critical_section();
    krnl::PHYS_PTR dest_page = tb::util::align_down(dest.addr, krnl::hal::mmu::page_size);
    long offset = dest.addr - dest_page.addr;
    uint8_t const *src_byte = static_cast<uint8_t const *>(src);
    long copy_len;
    for (long i = 0; i < len; src_byte += copy_len, dest_page.addr += krnl::hal::mmu::page_size, i += copy_len, offset = 0) {
        long max_len = krnl::hal::mmu::page_size - offset;
        copy_len = len - i;
        if (max_len < copy_len) {
            copy_len = max_len;
        }
        krnl::hal::mmu::scratch_map(dest_page);
        tb::memory::copy((char *)krnl::hal::mmu::scratch_map_base() + offset, src_byte, copy_len);
    }
    leave_critical_section();
}
void krnl::set(krnl::PHYS_PTR dest, int byte, long len) {
    enter_critical_section();
    krnl::PHYS_PTR dest_page = tb::util::align_down(dest.addr, krnl::hal::mmu::page_size);
    long offset = dest.addr - dest_page.addr;
    long copy_len;
    for (long i = 0; i < len; dest_page.addr += krnl::hal::mmu::page_size, i += copy_len, offset = 0) {
        long max_len = krnl::hal::mmu::page_size - offset;
        copy_len = len - i;
        if (max_len < copy_len) {
            copy_len = max_len;
        }
        krnl::hal::mmu::scratch_map(dest_page);
        tb::memory::set((char *)krnl::hal::mmu::scratch_map_base() + offset, byte, copy_len);
    }
    leave_critical_section();
}
uint8_t krnl::peek8(krnl::PHYS_PTR at) {
    uint8_t result;
    krnl::copy_in(&result, at, sizeof(result));
    return result;
}
uint16_t krnl::peek16(krnl::PHYS_PTR at) {
    uint16_t result;
    krnl::copy_in(&result, at, sizeof(result));
    return result;
}
uint32_t krnl::peek32(krnl::PHYS_PTR at) {
    uint32_t result;
    krnl::copy_in(&result, at, sizeof(result));
    return result;
}
void krnl::poke8(krnl::PHYS_PTR to, uint8_t val) {
    krnl::copy_out(to, &val, sizeof(val));
}
void krnl::poke16(krnl::PHYS_PTR to, uint16_t val) {
    krnl::copy_out(to, &val, sizeof(val));
}
void krnl::poke32(krnl::PHYS_PTR to, uint32_t val) {
    krnl::copy_out(to, &val, sizeof(val));
}
void krnl::copy(krnl::PHYS_PTR dest, krnl::PHYS_PTR src, long len) {
    for (long i = 0; i < len; i++) {
        krnl::PHYS_PTR dest_ptr = dest.addr + i;
        krnl::PHYS_PTR src_ptr = src.addr + i;
        krnl::poke8(dest_ptr, krnl::peek8(src_ptr));
    }
}

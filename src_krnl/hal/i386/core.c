// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include "internal.h"
#include "sections.h"
#include <kernel/core.h>
#include <kernel/hal.h>
#include <kernel/mem/pmm.h>
#include <kernel/msg.h>
#include <kernel/phys.h>
#include <kernel/result.h>
#include <kernel/syscall.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/base.h>
#include <toolbox/ctors.h>

static MSG msg = {.prefix_ = "i386"};

enum { SERIAL_BAUD_RATE = 115200 };

// Global state ============================================================*===

static HAL_SERIAL s_serial;

// Initialization ==============================================================

__attribute__((noreturn)) void hal_i386_init(uint32_t extended_mem_size, uint32_t conventional_mem_size) {
    run_constructors();
    hal_serial_init(&s_serial, SERIAL_BAUD_RATE);
    printf("\033[?7h"); // Enable line-wrapping (Either QEMU or GRUB seems to disable this)
    hal_i386_mmu_init();
    hal_i386_gdt_init();
    hal_i386_idt_init();
    hal_i386_gdt_load();
    hal_i386_gdt_reload_selectors();
    hal_i386_idt_load();
    hal_i386_trap_init();
    uintptr_t conventional_mem_end = conventional_mem_size & ~((uintptr_t)hal_mmu_page_size - 1);
    uintptr_t free_phys_start = (uintptr_t)KERNEL_PHYS_END;
    if (conventional_mem_end > free_phys_start) {
        long page_count = (conventional_mem_end - free_phys_start) / hal_mmu_page_size;
        msg("%ldK conventional memory - [%08lX, %08lX)...", (page_count * 4096) / 1024, (unsigned long)free_phys_start, (unsigned long)conventional_mem_end);
        RESULT res = pmm_register_phys_range((PHYS_PTR){.phys_addr = free_phys_start}, page_count);
        if (res != RESULT_OK) {
            msg("> Failed to register (Error %x: %s)", res, strerror(res));
        }
    }

    uintptr_t high_mem_start = 0x100000;
    uintptr_t high_mem_end = high_mem_start + extended_mem_size;
    if (free_phys_start < high_mem_start) {
        free_phys_start = high_mem_start;
    }
    if (high_mem_end > free_phys_start) {
        long page_count = (high_mem_end - free_phys_start) / hal_mmu_page_size;
        msg("%ldK extended memory - [%08lX, %08lX)...", (page_count * 4096) / 1024, (unsigned long)free_phys_start, (unsigned long)high_mem_end);
        RESULT res = pmm_register_phys_range((PHYS_PTR){.phys_addr = free_phys_start}, page_count);
        if (res != RESULT_OK) {
            msg("> Failed to register (Error %x: %s)", res, strerror(res));
        }
    }
    hal_i386_pic_init();
    hal_i386_pit_init();
    hal_cpu_sti();
    msg("HAL Initialization complete. Starting kernel...");
    kmain();
}

// hal_console =================================================================

void hal_console_write(int chr) {
    if (chr == '\n') {
        hal_serial_write_byte(&s_serial, '\r');
    }
    hal_serial_write_byte(&s_serial, chr);
}
int hal_console_read(void) {
    return hal_serial_read_byte(&s_serial);
}

// hal_io ======================================================================

void hal_io_out8(HAL_PORT_ADDR port, uint8_t value) {
    __asm__ volatile("outb %%al, %%dx" ::"d"(port), "a"(value));
}
void hal_io_out16(HAL_PORT_ADDR port, uint16_t value) {
    __asm__ volatile("out %%ax, %%dx" ::"d"(port), "a"(value));
}
void hal_io_out32(HAL_PORT_ADDR port, uint32_t value) {
    __asm__ volatile("out %%eax, %%dx" ::"d"(port), "a"(value));
}
uint8_t hal_io_in8(HAL_PORT_ADDR port) {
    uint8_t result = 0;
    __asm__ volatile("in %%dx, %%al" : "=a"(result) : "d"(port));
    return result;
}
uint16_t hal_io_in16(HAL_PORT_ADDR port) {
    uint16_t result = 0;
    __asm__ volatile("in %%dx, %%ax" : "=a"(result) : "d"(port));
    return result;
}
uint32_t hal_io_in32(HAL_PORT_ADDR port) {
    uint32_t result = 0;
    __asm__ volatile("in %%dx, %%eax" : "=a"(result) : "d"(port));
    return result;
}
void hal_io_in16_rep(HAL_PORT_ADDR port, void *buf, size_t len) {
    __asm__ volatile("rep insw" ::"d"(port), "D"(buf), "c"(len));
}

// hal_system_reboot ==================================================================

// https://wiki.osdev.org/Reboot
void hal_system_reboot(void) {
    // First we try 8042 KBC reset =============================================

    const HAL_PORT_ADDR KBC_DATA = 0x60;
    const HAL_PORT_ADDR KBC_CTRL = 0x64; // Control register(OUT) / Status port(IN)

    const unsigned KBC_OUTPUT_BUF_FULL = 1 << 0;
    const unsigned KBC_INPUT_BUF_FULL = 1 << 1;
    const unsigned KBC_RESET_SYSTEM = 0xfe; // Reset command

    hal_cpu_cli();
    while (1) {
        if (hal_io_in8(KBC_CTRL) & KBC_OUTPUT_BUF_FULL) {
            hal_io_in8(KBC_DATA);
        }
        if (!(hal_io_in8(KBC_CTRL) & KBC_INPUT_BUF_FULL)) {
            break;
        }
    }
    hal_io_out8(KBC_CTRL, KBC_RESET_SYSTEM);

    // Halt CPU if it didn't work ==============================================
    halt_cpu();
}

// hal_syscall =================================================================

uint32_t HAL_SYSCALL_TRAP_NUM = 0xa1;

void hal_syscall_unpack_input(SYSCALL_INPUT *input_out, HAL_TRAP_FRAME const *frame) {
    input_out->syscall_num = frame->eax;
    input_out->args[0] = frame->ebx;
    input_out->args[1] = frame->ecx;
    input_out->args[2] = frame->edx;
    input_out->args[3] = frame->edi;
}
void hal_syscall_prepare_return(HAL_TRAP_FRAME *frame_out, uint32_t result) {
    frame_out->eax = result;
}

// Misc ====================================================================*===

void hal_cpu_cli(void) {
    __asm__ volatile("cli");
}
void hal_cpu_sti(void) {
    __asm__ volatile("sti");
}
bool hal_cpu_is_irq_enabled(void) {
    return i386_cpu_get_eflags() & HAL_I386_EFLAGS_IF;
}
void hal_cpu_hlt(void) {
    __asm__ volatile("hlt");
}
uint32_t i386_cpu_get_eflags(void) {
    uint32_t result = 0;
    __asm__ volatile(
        "pushf\n"
        "pop %%eax" : "=a"(result));
    return result;
}
void hal_cpu_flush_tlb(void) {
    __asm__ volatile(
        "mov %cr3, %eax\n"
        "mov %eax, %cr3");
}
uint32_t hal_i386_cpu_read_cr0(void) {
    uint32_t cr0;
    __asm__ volatile("mov %%cr0, %%eax" : "=a"(cr0));
    return cr0;
}
uint32_t hal_i386_cpu_read_cr2(void) {
    uint32_t cr2;
    __asm__ volatile("mov %%cr2, %%eax" : "=a"(cr2));
    return cr2;
}
void hal_i386_cpu_load_cr3(uint32_t cr3) {
    __asm__ volatile("mov %%eax, %%cr3" ::"a"(cr3));
}

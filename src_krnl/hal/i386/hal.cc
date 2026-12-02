/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "hal_ext.hh"
#include "hal_sections.hh"
#include "kernel/mem.hh"
#include "multiboot.h"
#include <kernel/hal.hh>
#include <kernel/kernel.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox.hh>

#define SERIAL_BAUD_RATE 115200

/* Global state ***************************************************************/

static HAL_SERIAL s_serial;

/* Initialization *************************************************************/

typedef void (*KERNEL_CONSTRUCTOR)(void);

extern "C" {
extern KERNEL_CONSTRUCTOR __kernel_ctors_begin__[];
extern KERNEL_CONSTRUCTOR __kernel_ctors_end__[];
extern KERNEL_CONSTRUCTOR __kernel_init_array_begin__[];
extern KERNEL_CONSTRUCTOR __kernel_init_array_end__[];

void hal_i386_run_constructors(void) {
    KERNEL_CONSTRUCTOR *ctor;

    ctor = __kernel_ctors_end__;
    while (ctor > __kernel_ctors_begin__) {
        ctor--;
        if (*ctor != 0 && (uintptr_t)*ctor != (uintptr_t)-1) {
            (*ctor)();
        }
    }

    for (ctor = __kernel_init_array_begin__; ctor < __kernel_init_array_end__; ++ctor) {
        if (*ctor != 0) {
            (*ctor)();
        }
    }
}
}

extern "C" __attribute__((noreturn)) void hal_i386_init(uint32_t mb_magic_or_mem_size, PHYS_PTR mb_info_addr) {
    hal_i386_run_constructors();
    hal_serial_init(&s_serial, SERIAL_BAUD_RATE);
    tb_printf("\033[?7h"); /* Enable line-wrapping (Either QEMU or GRUB seems to disable this)*/
    hal_i386_mmu_init();
    hal_i386_mmu_write_protect_kernel_text();
    if (!(hal_i386_read_cr0() & (1 << 16))) {
        /* CR0.WP should've been enabled during early boot process, but if it isn't, the CPU probably doesn't support the feature. */
        tb_printf("Warning: CR0.WP does not work. Kernel cannot be write-protected.\n");
    }
    hal_i386_gdt_init();
    hal_i386_idt_init();
    hal_i386_mmu_write_protect_after_early_init();
    /* TODO: Init traps */
    hal_i386_gdt_load();
    hal_i386_reload_selectors();
    hal_i386_idt_load();
    hal_i386_trap_init();
    if (mb_magic_or_mem_size != MULTIBOOT_BOOTLOADER_MAGIC) {
        tb_printf("Warning: Invalid Multiboot magic found. Assuming we are using custom bootloader.\n");
        tb_printf("> EXPECTED: %08X\n", MULTIBOOT_BOOTLOADER_MAGIC);
        tb_printf("> GOT: %08lX\n", (unsigned long)mb_magic_or_mem_size);
        uintptr_t high_mem_start = 0x100000;
        uintptr_t high_mem_end = high_mem_start + mb_magic_or_mem_size;
        uintptr_t kernel_paddr_end = (uintptr_t)HAL_I386__KERNEL_PHYSICAL_ADDR_END;
        if (high_mem_end > kernel_paddr_end) {
            pmm_register_mem((PHYS_PTR){kernel_paddr_end}, (high_mem_end - kernel_paddr_end) / hal_mmu_page_size);
        }
    } else {
        hal_i386_multiboot_parse(mb_info_addr);
    }
    hal_i386_pic_init();
    hal_i386_pit_init();
    hal_sti();
    kmain();
}

/* hal_console ****************************************************************/

void hal_console_write(int chr) {
    hal_serial_write_byte(&s_serial, chr);
}
int hal_console_read(void) {
    return hal_serial_read_byte(&s_serial);
}

/* hal_io *********************************************************************/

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

/* hal_reboot *****************************************************************/

/* https://wiki.osdev.org/Reboot */
void hal_reboot(void) {
    /* First we try 8042 KBC reset ********************************************/

    const HAL_PORT_ADDR KBC_DATA = 0x60;
    const HAL_PORT_ADDR KBC_CTRL = 0x64; /* Control register(OUT) / Status port(IN) */

    const unsigned KBC_OUTPUT_BUFFER_FULL = 1 << 0;
    const unsigned KBC_INPUT_BUFFER_FULL = 1 << 1;
    const unsigned KBC_RESET_SYSTEM = 0xfe; /* Reset command */

    hal_cli();
    while (1) {
        if (hal_io_in8(KBC_CTRL) & KBC_OUTPUT_BUFFER_FULL) {
            hal_io_in8(KBC_DATA);
        }
        if (!(hal_io_in8(KBC_CTRL) & KBC_INPUT_BUFFER_FULL)) {
            break;
        }
    }
    hal_io_out8(KBC_CTRL, KBC_RESET_SYSTEM);

    /* Halt CPU if it didn't work *********************************************/
    hcf();
}

/* hal_syscall ****************************************************************/

uint32_t hal_syscall_trap_number = 0xa1;

void hal_syscall_unpack_input(SYSCALL_INPUT *input_out, HAL_TRAP_FRAME const *frame) {
    input_out->func = frame->eax;
    input_out->args[0] = frame->ebx;
    input_out->args[1] = frame->ecx;
    input_out->args[2] = frame->edx;
    input_out->args[3] = frame->edi;
}
void hal_syscall_prepare_return(HAL_TRAP_FRAME *frame_out, uint32_t result) {
    frame_out->eax = result;
}

/* Misc ***********************************************************************/

void hal_cli(void) {
    __asm__ volatile("cli");
}
void hal_sti(void) {
    __asm__ volatile("sti");
}
bool hal_is_irq_enabled(void) {
    return hal_i386_get_eflags() & HAL_I386_EFLAGS_IF;
}
void hal_hlt(void) {
    __asm__ volatile("hlt");
}
uint32_t hal_i386_get_eflags(void) {
    uint32_t result = 0;
    __asm__ volatile(
        "pushf\n"
        "pop %%eax" : "=a"(result));
    return result;
}
void hal_i386_rdtsc(uint32_t *high_out, uint32_t *low_out) {
    uint32_t low, high;
    __asm__ volatile("rdtsc" : "=a"(low), "=d"(high));
    *low_out = low;
    *high_out = high;
}
void hal_invlpg(void *ptr) {
    __asm__ volatile("invlpg (%%eax)" : : "a"(ptr));
}
void hal_flush_tlb(void) {
    __asm__ volatile(
        "mov %cr3, %eax\n"
        "mov %eax, %cr3");
}
uint32_t hal_i386_read_cr0(void) {
    uint32_t cr0;
    __asm__ volatile("mov %%cr0, %%eax" : "=a"(cr0));
    return cr0;
}
uint32_t hal_i386_read_cr2(void) {
    uint32_t cr0;
    __asm__ volatile("mov %%cr2, %%eax" : "=a"(cr0));
    return cr0;
}

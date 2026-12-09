/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "internal.hh"
#include "sections.hh"
#include <kernel/core.hh>
#include <kernel/hal.hh>
#include <kernel/mem/pmm.hh>
#include <kernel/phys.hh>
#include <kernel/result.hh>
#include <kernel/syscall.hh>
#include <multiboot.h>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/base.hh>

enum { SERIAL_BAUD_RATE = 115200 };

/* Global state ***************************************************************/

static krnl::hal::SERIAL s_serial;

/* Initialization *************************************************************/

typedef void (*KERNEL_CONSTRUCTOR)(void);

extern "C" {
extern KERNEL_CONSTRUCTOR __kernel_ctors_begin__[];
extern KERNEL_CONSTRUCTOR __kernel_ctors_end__[];
extern KERNEL_CONSTRUCTOR __kernel_init_array_begin__[];
extern KERNEL_CONSTRUCTOR __kernel_init_array_end__[];

static void run_constructors(void) {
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

extern "C" __attribute__((noreturn)) void hal_i386_init(uint32_t mb_magic_or_mem_size, krnl::PHYS_PTR mb_info_addr) {
    run_constructors();
    krnl::hal::serial_init(&s_serial, SERIAL_BAUD_RATE);
    tb_printf("\033[?7h"); /* Enable line-wrapping (Either QEMU or GRUB seems to disable this)*/
    krnl::hal::i386_mmu_init();
    krnl::hal::i386_gdt_init();
    krnl::hal::i386_idt_init();
    /* TODO: Init traps */
    krnl::hal::i386_gdt_load();
    krnl::hal::i386_gdt_reload_selectors();
    krnl::hal::i386_idt_load();
    krnl::hal::i386_trap_init();
    if (mb_magic_or_mem_size != MULTIBOOT_BOOTLOADER_MAGIC) {
        tb_printf("Using custom bootloader.\n");
        uintptr_t conventional_memory_end = mb_info_addr.addr & ~((uintptr_t)krnl::hal::mmu_page_size - 1);
        uintptr_t kernel_paddr_end = (uintptr_t)krnl::hal::physical_addr_end;
        if (conventional_memory_end > kernel_paddr_end) {
            long page_count = (conventional_memory_end - kernel_paddr_end) / krnl::hal::mmu_page_size;
            tb_printf("Registering conventional memory: [%08lX, %08lX) (%ld pages)...\n",
                      (unsigned long)kernel_paddr_end, (unsigned long)conventional_memory_end, page_count);
            krnl::RESULT res = krnl::pmm::register_mem((krnl::PHYS_PTR){kernel_paddr_end}, page_count);
            tb_printf("Conventional memory registration %s.\n", res == krnl::RESULT_OK ? "complete" : "failed");
        }

        uintptr_t high_mem_start = 0x100000;
        uintptr_t high_mem_end = high_mem_start + mb_magic_or_mem_size;
        if (kernel_paddr_end < high_mem_start) {
            kernel_paddr_end = high_mem_start;
        }
        if (high_mem_end > kernel_paddr_end) {
            long page_count = (high_mem_end - kernel_paddr_end) / krnl::hal::mmu_page_size;
            tb_printf("Registering extended memory: [%08lX, %08lX) (%ld pages)...\n",
                      (unsigned long)kernel_paddr_end, (unsigned long)high_mem_end, page_count);
            krnl::RESULT res = krnl::pmm::register_mem((krnl::PHYS_PTR){kernel_paddr_end}, page_count);
            tb_printf("Extended memory registration %s.\n", res == krnl::RESULT_OK ? "complete" : "failed");
        }
    } else {
        krnl::hal::i386_multiboot_parse(mb_info_addr);
    }
    tb_printf("Initializing PIC...\n");
    krnl::hal::i386_pic_init();
    tb_printf("Initializing PIT...\n");
    krnl::hal::i386_pit_init();
    krnl::hal::cpu_sti();
    tb_printf("Entering kernel main...\n");
    krnl::kmain();
}

/* hal_console ****************************************************************/

void krnl::hal::console_write(int chr) {
    krnl::hal::serial_write_byte(&s_serial, chr);
}
int krnl::hal::console_read(void) {
    return krnl::hal::serial_read_byte(&s_serial);
}

/* hal_io *********************************************************************/

void krnl::hal::io_out8(krnl::hal::PORT_ADDR port, uint8_t value) {
    __asm__ volatile("outb %%al, %%dx" ::"d"(port), "a"(value));
}
void krnl::hal::io_out16(krnl::hal::PORT_ADDR port, uint16_t value) {
    __asm__ volatile("out %%ax, %%dx" ::"d"(port), "a"(value));
}
void krnl::hal::io_out32(krnl::hal::PORT_ADDR port, uint32_t value) {
    __asm__ volatile("out %%eax, %%dx" ::"d"(port), "a"(value));
}
uint8_t krnl::hal::io_in8(krnl::hal::PORT_ADDR port) {
    uint8_t result = 0;
    __asm__ volatile("in %%dx, %%al" : "=a"(result) : "d"(port));
    return result;
}
uint16_t krnl::hal::io_in16(krnl::hal::PORT_ADDR port) {
    uint16_t result = 0;
    __asm__ volatile("in %%dx, %%ax" : "=a"(result) : "d"(port));
    return result;
}
uint32_t krnl::hal::io_in32(krnl::hal::PORT_ADDR port) {
    uint32_t result = 0;
    __asm__ volatile("in %%dx, %%eax" : "=a"(result) : "d"(port));
    return result;
}
void krnl::hal::io_in16_rep(krnl::hal::PORT_ADDR port, void *buf, size_t len) {
    __asm__ volatile("rep insw" ::"d"(port), "D"(buf), "c"(len));
}

/* krnl::hal::system_reboot *****************************************************************/

/* https://wiki.osdev.org/Reboot */
void krnl::hal::system_reboot(void) {
    /* First we try 8042 KBC reset ********************************************/

    const krnl::hal::PORT_ADDR KBC_DATA = 0x60;
    const krnl::hal::PORT_ADDR KBC_CTRL = 0x64; /* Control register(OUT) / Status port(IN) */

    const unsigned KBC_OUTPUT_BUFFER_FULL = 1 << 0;
    const unsigned KBC_INPUT_BUFFER_FULL = 1 << 1;
    const unsigned KBC_RESET_SYSTEM = 0xfe; /* Reset command */

    krnl::hal::cpu_cli();
    while (1) {
        if (krnl::hal::io_in8(KBC_CTRL) & KBC_OUTPUT_BUFFER_FULL) {
            krnl::hal::io_in8(KBC_DATA);
        }
        if (!(krnl::hal::io_in8(KBC_CTRL) & KBC_INPUT_BUFFER_FULL)) {
            break;
        }
    }
    krnl::hal::io_out8(KBC_CTRL, KBC_RESET_SYSTEM);

    /* Halt CPU if it didn't work *********************************************/
    krnl::halt_cpu();
}

/* hal_syscall ****************************************************************/

uint32_t krnl::hal::SYSCALL_TRAP_NUMBER = 0xa1;

void krnl::hal::syscall_unpack_input(krnl::SYSCALL_INPUT *input_out, krnl::hal::TRAP_FRAME const *frame) {
    input_out->func = frame->eax;
    input_out->args[0] = frame->ebx;
    input_out->args[1] = frame->ecx;
    input_out->args[2] = frame->edx;
    input_out->args[3] = frame->edi;
}
void krnl::hal::syscall_prepare_return(krnl::hal::TRAP_FRAME *frame_out, uint32_t result) {
    frame_out->eax = result;
}

/* Misc ***********************************************************************/

void krnl::hal::cpu_cli(void) {
    __asm__ volatile("cli");
}
void krnl::hal::cpu_sti(void) {
    __asm__ volatile("sti");
}
bool krnl::hal::cpu_is_irq_enabled(void) {
    return krnl::hal::i386_cpu_get_eflags() & HAL_I386_EFLAGS_IF;
}
void krnl::hal::cpu_hlt(void) {
    __asm__ volatile("hlt");
}
uint32_t krnl::hal::i386_cpu_get_eflags(void) {
    uint32_t result = 0;
    __asm__ volatile(
        "pushf\n"
        "pop %%eax" : "=a"(result));
    return result;
}
void krnl::hal::cpu_flush_tlb(void) {
    __asm__ volatile(
        "mov %cr3, %eax\n"
        "mov %eax, %cr3");
}
uint32_t krnl::hal::i386_cpu_read_cr0(void) {
    uint32_t cr0;
    __asm__ volatile("mov %%cr0, %%eax" : "=a"(cr0));
    return cr0;
}
uint32_t krnl::hal::i386_cpu_read_cr2(void) {
    uint32_t cr2;
    __asm__ volatile("mov %%cr2, %%eax" : "=a"(cr2));
    return cr2;
}
void krnl::hal::i386_cpu_load_cr3(uint32_t cr3) {
    __asm__ volatile("mov %%eax, %%cr3" ::"a"(cr3));
}

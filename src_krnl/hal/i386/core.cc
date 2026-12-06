/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "internal.hh"
#include "kernel/mem.hh"
#include "sections.hh"
#include <kernel/hal.hh>
#include <kernel/kernel.hh>
#include <multiboot.h>
#include <stddef.h>
#include <stdint.h>
#include <toolbox.hh>

#define SERIAL_BAUD_RATE 115200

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
    krnl::hal::serial::init(&s_serial, SERIAL_BAUD_RATE);
    tb_printf("\033[?7h"); /* Enable line-wrapping (Either QEMU or GRUB seems to disable this)*/
    krnl::hal::i386::mmu::init();
    krnl::hal::i386::gdt::init();
    krnl::hal::i386::idt::init();
    /* TODO: Init traps */
    krnl::hal::i386::gdt::load();
    krnl::hal::i386::gdt::reload_selectors();
    krnl::hal::i386::idt::load();
    krnl::hal::i386::trap::init();
    if (mb_magic_or_mem_size != MULTIBOOT_BOOTLOADER_MAGIC) {
        tb_printf("Using custom bootloader. Extended memory size=%lu bytes.\n", (unsigned long)mb_magic_or_mem_size);
        uintptr_t high_mem_start = 0x100000;
        uintptr_t high_mem_end = high_mem_start + mb_magic_or_mem_size;
        uintptr_t kernel_paddr_end = (uintptr_t)HAL_I386__KERNEL_PHYSICAL_ADDR_END;
        if (high_mem_end > kernel_paddr_end) {
            long page_count = (high_mem_end - kernel_paddr_end) / krnl::hal::mmu::page_size;
            tb_printf("Registering physical memory: [%08lX, %08lX) (%ld pages)...\n",
                      (unsigned long)kernel_paddr_end, (unsigned long)high_mem_end, page_count);
            krnl::RESULT res = krnl::pmm::register_mem((krnl::PHYS_PTR){kernel_paddr_end}, page_count);
            tb_printf("Physical memory registration %s.\n", res == krnl::RESULT_OK ? "complete" : "failed");
        }
    } else {
        krnl::hal::i386::multiboot::parse(mb_info_addr);
    }
    tb_printf("Initializing PIC...\n");
    krnl::hal::i386::pic::init();
    tb_printf("Initializing PIT...\n");
    krnl::hal::i386::pit::init();
    krnl::hal::cpu::sti();
    tb_printf("Entering kernel main...\n");
    krnl::kmain();
}

/* hal_console ****************************************************************/

void krnl::hal::console::write(int chr) {
    krnl::hal::serial::write_byte(&s_serial, chr);
}
int krnl::hal::console::read(void) {
    return krnl::hal::serial::read_byte(&s_serial);
}

/* hal_io *********************************************************************/

void krnl::hal::io::out8(krnl::hal::PORT_ADDR port, uint8_t value) {
    __asm__ volatile("outb %%al, %%dx" ::"d"(port), "a"(value));
}
void krnl::hal::io::out16(krnl::hal::PORT_ADDR port, uint16_t value) {
    __asm__ volatile("out %%ax, %%dx" ::"d"(port), "a"(value));
}
void krnl::hal::io::out32(krnl::hal::PORT_ADDR port, uint32_t value) {
    __asm__ volatile("out %%eax, %%dx" ::"d"(port), "a"(value));
}
uint8_t krnl::hal::io::in8(krnl::hal::PORT_ADDR port) {
    uint8_t result = 0;
    __asm__ volatile("in %%dx, %%al" : "=a"(result) : "d"(port));
    return result;
}
uint16_t krnl::hal::io::in16(krnl::hal::PORT_ADDR port) {
    uint16_t result = 0;
    __asm__ volatile("in %%dx, %%ax" : "=a"(result) : "d"(port));
    return result;
}
uint32_t krnl::hal::io::in32(krnl::hal::PORT_ADDR port) {
    uint32_t result = 0;
    __asm__ volatile("in %%dx, %%eax" : "=a"(result) : "d"(port));
    return result;
}
void krnl::hal::io::in16_rep(krnl::hal::PORT_ADDR port, void *buf, size_t len) {
    __asm__ volatile("rep insw" ::"d"(port), "D"(buf), "c"(len));
}

/* krnl::hal::system::reboot *****************************************************************/

/* https://wiki.osdev.org/Reboot */
void krnl::hal::system::reboot(void) {
    /* First we try 8042 KBC reset ********************************************/

    const krnl::hal::PORT_ADDR KBC_DATA = 0x60;
    const krnl::hal::PORT_ADDR KBC_CTRL = 0x64; /* Control register(OUT) / Status port(IN) */

    const unsigned KBC_OUTPUT_BUFFER_FULL = 1 << 0;
    const unsigned KBC_INPUT_BUFFER_FULL = 1 << 1;
    const unsigned KBC_RESET_SYSTEM = 0xfe; /* Reset command */

    krnl::hal::cpu::cli();
    while (1) {
        if (krnl::hal::io::in8(KBC_CTRL) & KBC_OUTPUT_BUFFER_FULL) {
            krnl::hal::io::in8(KBC_DATA);
        }
        if (!(krnl::hal::io::in8(KBC_CTRL) & KBC_INPUT_BUFFER_FULL)) {
            break;
        }
    }
    krnl::hal::io::out8(KBC_CTRL, KBC_RESET_SYSTEM);

    /* Halt CPU if it didn't work *********************************************/
    krnl::halt_cpu();
}

/* hal_syscall ****************************************************************/

uint32_t krnl::hal::syscall::trap_number = 0xa1;

void krnl::hal::syscall::unpack_input(krnl::SYSCALL_INPUT *input_out, krnl::hal::TRAP_FRAME const *frame) {
    input_out->func = frame->eax;
    input_out->args[0] = frame->ebx;
    input_out->args[1] = frame->ecx;
    input_out->args[2] = frame->edx;
    input_out->args[3] = frame->edi;
}
void krnl::hal::syscall::prepare_return(krnl::hal::TRAP_FRAME *frame_out, uint32_t result) {
    frame_out->eax = result;
}

/* Misc ***********************************************************************/

void krnl::hal::cpu::cli(void) {
    __asm__ volatile("cli");
}
void krnl::hal::cpu::sti(void) {
    __asm__ volatile("sti");
}
bool krnl::hal::cpu::is_irq_enabled(void) {
    return krnl::hal::i386::cpu::get_eflags() & HAL_I386_EFLAGS_IF;
}
void krnl::hal::cpu::hlt(void) {
    __asm__ volatile("hlt");
}
uint32_t krnl::hal::i386::cpu::get_eflags(void) {
    uint32_t result = 0;
    __asm__ volatile(
        "pushf\n"
        "pop %%eax" : "=a"(result));
    return result;
}
void krnl::hal::cpu::flush_tlb(void) {
    __asm__ volatile(
        "mov %cr3, %eax\n"
        "mov %eax, %cr3");
}
uint32_t krnl::hal::i386::cpu::read_cr0(void) {
    uint32_t cr0;
    __asm__ volatile("mov %%cr0, %%eax" : "=a"(cr0));
    return cr0;
}
uint32_t krnl::hal::i386::cpu::read_cr2(void) {
    uint32_t cr2;
    __asm__ volatile("mov %%cr2, %%eax" : "=a"(cr2));
    return cr2;
}
void krnl::hal::i386::cpu::load_cr3(uint32_t cr3) {
    __asm__ volatile("mov %%eax, %%cr3" ::"a"(cr3));
}

/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "boot1.hh"
#include "serial.hh"
#include <elf.h>
extern "C" {
#include <elf/elf.h>
}
#include <stddef.h>
#include <stdint.h>
#include <toolbox.hh>

#define SERIAL_BAUD_RATE 115200

static SERIAL s_serial;

typedef void (*BOOT1_CONSTRUCTOR)(void);

extern "C" {
extern BOOT1_CONSTRUCTOR __boot1_pm_ctors_begin__[];
extern BOOT1_CONSTRUCTOR __boot1_pm_ctors_end__[];
extern BOOT1_CONSTRUCTOR __boot1_pm_init_array_begin__[];
extern BOOT1_CONSTRUCTOR __boot1_pm_init_array_end__[];

static void boot1_pm_run_constructors(void) {
    BOOT1_CONSTRUCTOR *ctor;

    ctor = __boot1_pm_ctors_end__;
    while (ctor > __boot1_pm_ctors_begin__) {
        ctor--;
        if (*ctor != 0 && (uintptr_t)*ctor != (uintptr_t)-1) {
            (*ctor)();
        }
    }

    for (ctor = __boot1_pm_init_array_begin__; ctor < __boot1_pm_init_array_end__; ++ctor) {
        if (*ctor != 0) {
            (*ctor)();
        }
    }
}
}

typedef void(ENTRYPOINT)(void);

static void send_kbc_command(int cmd) {
    while ((io_in8(0x64) & 0x2) != 0) {
    }
    io_out8(0x64, cmd);
}
static int kbc_recv_data(void) {
    while ((io_in8(0x64) & 0x1) == 0) {
    }
    return io_in8(0x60);
}
static void kbc_send_data(int data) {
    while ((io_in8(0x64) & 0x2) != 0) {
    }
    io_out8(0x60, data);
}

static char loading_chars[] = {'|', '/', '-', '\\'};
static int loading_char_idx = 0;
static void print_loading_indicator(void) {
    serial_write_byte(&s_serial, loading_chars[loading_char_idx]);
    tb_printf("\b");
    loading_char_idx++;
    loading_char_idx %= sizeof(loading_chars) / sizeof(*loading_chars);
}

extern "C" void boot1_pm_main(void *program, size_t program_len, long memory_size) {
    boot1_pm_run_constructors();
    serial_init(&s_serial, SERIAL_BAUD_RATE);
    tb_printf("Entered 32-bit mode. Extended memory size=%ld\n", memory_size);

    tb_printf("[....] Test and disable A20 gate...");
    while (1) {
        print_loading_indicator();
        uint32_t volatile *odd_meg_addr = (uint32_t volatile *)0x107c00;
        uint32_t volatile *even_meg_addr = (uint32_t volatile *)0x007c00;
        *odd_meg_addr = (uint32_t)odd_meg_addr;
        *even_meg_addr = (uint32_t)even_meg_addr;
        if (*odd_meg_addr != *even_meg_addr) {
            tb_printf(" \r[DONE]\n");
            break;
        }
        /* We need to disable A20 gate ****************************************/
        send_kbc_command(0xad); /* Disable keyboard interface */
        send_kbc_command(0xd0); /* Read output port */
        unsigned old = kbc_recv_data();
        send_kbc_command(0xd1); /* Write output port */
        kbc_send_data(old | 0x02);
        send_kbc_command(0xae); /* Enable keyboard interface */
    }

    elf_t elf;
    tb_printf("[....] Load ELF header...");
    if (elf_newFile(program, program_len, &elf) < 0) {
        tb_printf(" \r[FAIL]\n");
        while (1) {
        }
    }
    tb_printf(" \r[ OK ]\n");

    tb_printf("[....] Load ELF software...");
    void *entrypoint = (void *)elf_getEntryPoint(&elf);
    elf_loadFile(&elf, PHYSICAL);
    tb_printf(" \r[DONE]\n");
    tb_printf("Jumping to entrypoint@%p\n", entrypoint);

    __asm__ volatile(
        "jmp *%2"
        :
        : "a"(memory_size), "b"(0U), "r"(entrypoint)
        : "memory");

    __builtin_unreachable();

    while (1) {
    }
}

void _putchar(char chr) {
    serial_write_byte(&s_serial, chr);
}

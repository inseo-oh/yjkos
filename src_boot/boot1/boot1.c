/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "boot1.h"
#include "boot1_serial.h"
#include <elf.h>
#include <elf/elf.h>
#include <stddef.h>
#include <stdint.h>
#include <toolbox.h>

#define SERIAL_BAUD_RATE 115200

static SERIAL s_serial;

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

void boot1_pm_main(void *program, size_t program_len, long memory_size) {
    serial_init(&s_serial, SERIAL_BAUD_RATE);
    tb_printf("Entered 32-bit mode. Extended memory size=%ld\n", memory_size);

    tb_printf("Test and disable A20 gate...");
    while (1) {
        uint32_t volatile *odd_meg_addr = (uint32_t volatile *)0x107c00;
        uint32_t volatile *even_meg_addr = (uint32_t volatile *)0x007c00;
        *odd_meg_addr = (uint32_t)odd_meg_addr;
        *even_meg_addr = (uint32_t)even_meg_addr;
        if (*odd_meg_addr != *even_meg_addr) {
            tb_printf("Disabled\n");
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
    if (elf_newFile(program, program_len, &elf) < 0) {
        tb_printf("Invalid ELF format\n");
        while (1) {
        }
    }
    void *entrypoint = (void *)elf_getEntryPoint(&elf);
    elf_loadFile(&elf, PHYSICAL);
    tb_printf("Load complete. entrypoint=%p\n", entrypoint);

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

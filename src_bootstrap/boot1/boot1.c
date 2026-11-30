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

void boot1_pm_main(void *program, size_t program_len, long memory_size) {
    serial_init(&s_serial, SERIAL_BAUD_RATE);
    tb_printf("Entered 32-bit mode. Extended memory size=%ld\n", memory_size);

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

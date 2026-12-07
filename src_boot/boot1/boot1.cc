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
#include <toolbox/base.hh>

static const int serial_baud_rate = 115200;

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

extern "C" void boot1_pm_main(void *program, size_t program_len, long memory_size) {
    boot1_pm_run_constructors();
    serial_init(&s_serial, serial_baud_rate);
    tb_printf("Entered 32-bit mode. Extended memory size=%ld\n", memory_size);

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

/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
.section .text
.code32
.global boot1_pm_entry

boot1_pm_entry:
    movw $0x10, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %fs
    movw %ax, %gs
    movw %ax, %ss
    movl $0x1fffc, %esp

    /* Zero protected-mode globals before running their constructors. */
    pushl %ecx
    movl $__boot1_pm_bss_begin__, %edi
    movl $__boot1_pm_bss_end__, %ecx
    subl %edi, %ecx
    xorl %eax, %eax
    cld
    rep stosb
    popl %ecx

    subl $8, %esp
    pushl %ecx          /* memory size */
    pushl %ebx          /* program_len */
    pushl $0x20000      /* program */
    call boot1_pm_main

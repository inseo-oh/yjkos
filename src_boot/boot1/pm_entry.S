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
    movl $0xa500, %esp

    /* Keep the kernel entry point and memory size across BSS initialization. */
    pushl %edx
    pushl %ecx
    movl $__boot1_pm_bss_begin__, %edi
    movl $__boot1_pm_bss_end__, %ecx
    subl %edi, %ecx
    xorl %eax, %eax
    cld
    rep stosb
    popl %ecx
    popl %edx

    movl %ecx, %eax
    xorl %ebx, %ebx
    jmp *%edx

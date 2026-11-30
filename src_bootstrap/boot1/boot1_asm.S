/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
.section .text.entry
.code16gcc
.global _start

_start:
    cli
    cld

    /* Copy BPB ***************************************************************/
    xorw %ax, %ax
    movw %ax, %ds

    movw $0x1000, %ax
    movw %ax, %es

    movw $0x7c03, %si
    movw $boot_bpb, %di
    movw $33, %cx
    rep movsb

    /* Setup segments *********************************************************/
    movw $0x1000, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %ss
    movl $0xfffc, %esp

    sti
    call boot1_main

10:
    jmp 10b
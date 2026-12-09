/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
.section .text.entry
.code16gcc
.global _start, enter_pm

_start:
    cli
    cld

    /* Copy BPB, Root directory, and FAT **************************************/
    xorw %ax, %ax
    movw %ax, %ds

    movw $0x0050, %ax
    movw %ax, %es

    /* Zero real-mode globals before copying boot data into them. */
    movl $__boot1_rm_bss_begin__, %edi
    movl $__boot1_rm_bss_end__, %ecx
    subl %edi, %ecx
    xorl %eax, %eax
    rep stosb

    /* Copy BPB */
    movw $0x7c03, %si
    movw $boot_bpb, %di
    movw $33, %cx
    rep movsb

    /* Copy root directory */
    movw $0x8000, %si
    movw $boot_root_dir, %di
    movw $512, %cx
    rep movsb

    /* Copy FAT */
    /* FIXME: This is hard-coded for 1.44MB floppy */
    movw $0x9000, %si
    movw $boot_fat, %di
    movw $4608, %cx
    rep movsb


    /* Setup segments *********************************************************/
    movw $0x0050, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %ss
    movl $0xa000, %esp

    sti
    call boot1_rm_run_constructors
    call boot1_main

10:
    jmp 10b

enter_pm:
    cli
    movl 4(%esp), %edx  /* kernel entry point */
    movl 8(%esp), %ecx  /* memory size */
    movl 12(%esp), %ebx /* conventional memory top */
    movl %cr0, %eax
    orl $1, %eax
    movl %eax, %cr0
    ljmpl $0x08, $boot1_pm_entry

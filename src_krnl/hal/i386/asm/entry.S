/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "../internal.hh"
#include <multiboot.h>

#define MB_MAGIC      MULTIBOOT_HEADER_MAGIC
#define MB_FLAGS      (MULTIBOOT_PAGE_ALIGN | MULTIBOOT_MEMORY_INFO)
#define MB_CHECKSUM   -(MB_MAGIC + MB_FLAGS)

/* Multiboot header */
.section .multiboot 
.align MULTIBOOT_INFO_ALIGN
.long MB_MAGIC
.long MB_FLAGS
.long MB_CHECKSUM

/******************************************************************************/
.section .text.init
.global hal_i386_kernelentry

#define PAGING_FLAGS   (HAL_I386_MMU_COMMON_FLAG_P | HAL_I386_MMU_COMMON_FLAG_RW)

hal_i386_kernelentry:
    /* Setup initial bootstrap stack */
    mov $earlystacktop, %esp

    /* Fill page table */
    /* -> Lower 2M directory contains code that we are running right now, so it must be 1:1 mapped */
    mov $0x00000000, %esi
    xor %edi, %edi
10:
    mov %esi, %ecx
    or $PAGING_FLAGS, %ecx
    mov %ecx, lower2mpagetable(,%edi,HAL_I386_MMU_ENTRY_SIZE)
    add $HAL_I386_MMU_PAGE_SIZE, %esi
    inc %edi
    cmp $HAL_I386_MMU_ENTRY_COUNT, %edi
    jne 10b
    /* -> Initialize kernel page table */
    mov $__physaddr_kernel_begin__, %esi
    xor %edi, %edi
10:
    /*
     * For now, we map everything since beginning of the kernel.
     * (Kernel will reconfigure memory mapping later)
     */
    mov %esi, %ecx
    or $PAGING_FLAGS, %ecx
    mov %ecx, kernelpagetable(,%edi,HAL_I386_MMU_ENTRY_SIZE)
    add $HAL_I386_MMU_PAGE_SIZE, %esi
    inc %edi
    cmp $(HAL_I386_MMU_KERNEL_BOOTSTRAP_PDE_COUNT * HAL_I386_MMU_ENTRY_COUNT), %edi
    jne 10b
    /* Initialize page directory */
    /* -> Lower 2M page table */
    mov $0, %edi
    mov $lower2mpagetable, %ecx
    or $PAGING_FLAGS, %ecx
    mov %ecx, pagedir(,%edi,HAL_I386_MMU_ENTRY_SIZE)
    /* -> Kernel page table */
    mov $HAL_I386_MMU_KERNEL_PDE_START, %edi
    mov $kernelpagetable, %ecx
    or $PAGING_FLAGS, %ecx
10:
    mov %ecx, pagedir(,%edi,HAL_I386_MMU_ENTRY_SIZE)
    add $HAL_I386_MMU_PAGE_SIZE, %ecx
    inc %edi
    cmp $(HAL_I386_MMU_KERNEL_PDE_START + HAL_I386_MMU_KERNEL_BOOTSTRAP_PDE_COUNT), %edi
    jne 10b
    /* -> Scratch mapping page table */
    mov $HAL_I386_MMU_SCRATCH_PDE, %edi
    mov $scratchpagetable, %ecx
    or $PAGING_FLAGS, %ecx
    mov %ecx, pagedir(,%edi,HAL_I386_MMU_ENTRY_SIZE)
    /* -> Map directory table itself to one of PDEs */
    mov $HAL_I386_MMU_PAGEDIR_PDE, %edi
    mov $pagedir, %ecx
    or $PAGING_FLAGS, %ecx
    mov %ecx, pagedir(,%edi,HAL_I386_MMU_ENTRY_SIZE)

    /* Enable paging */
    mov $pagedir, %esi
    mov %esi, %cr3
    mov %cr0, %esi
    or $0x80000000, %esi /* Enable CR0.PG */
    mov %esi, %cr0

    /* Switch to new stack */
    mov $stacktop, %esp

    /* Jump to main initialization code */
    mov $0, %ebp
    sub $8, %esp /* Subtract 8 bytes for 16-byte alignment */
    push %ebx
    push %eax
    call hal_i386_init

	cli
1:	hlt
	jmp 1b

/******************************************************************************/
.section .bss.init
.align 16

earlystackbottom:
.skip 4096
earlystacktop:

.align 4096
pagedir:
.skip HAL_I386_MMU_PAGE_SIZE
pagedirend:

.align 4096
lower2mpagetable:
.skip HAL_I386_MMU_PAGE_SIZE
lower2mpagetableend:

.align 4096
kernelpagetable:
.skip (HAL_I386_MMU_KERNEL_BOOTSTRAP_PDE_COUNT * HAL_I386_MMU_PAGE_SIZE)
kernelpagetableend:

.align 4096
scratchpagetable:
.skip HAL_I386_MMU_PAGE_SIZE
scratchpagetableend:

/******************************************************************************/

.section .bss

.align 4096
/*
 * A "trap" page that will be intentionally unmapped to immediately trigger page fault on stack overflow.
 * It won't prevent kernel from triple-fault, but at least it will do so with CR2 pointing to recongnizable
 * address, which will make debugging with emulators like QEMU a bit easier.
 */
.global hal_i386_stack_bottom_trap
hal_i386_stack_bottom_trap:
.skip 4096
hal_i386_stack_bottom_trapend:

stackbottom:
.skip 16384
stacktop:

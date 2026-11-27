/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef YJKERNEL_HAL_EXT_H__
#define YJKERNEL_HAL_EXT_H__

/* This file mostly uses #define(other than C types and functions) to share with assembly code. */

#define HAL_I586_MMU_COMMON_FLAG_P (1U << 0)
#define HAL_I586_MMU_COMMON_FLAG_RW (1U << 1)
#define HAL_I586_MMU_COMMON_FLAG_US (1U << 2)
#define HAL_I586_MMU_COMMON_FLAG_PWT (1U << 3)
#define HAL_I586_MMU_COMMON_FLAG_PCD (1U << 4)
#define HAL_I586_MMU_COMMON_FLAG_A (1U << 5)
#define HAL_I586_MMU_COMMON_FLAG_D (1U << 6)
#define HAL_I586_MMU_COMMON_FLAG_G (1U << 8)

#define HAL_I586_MMU_PDE_FLAG_P HAL_I586_MMU_COMMON_FLAG_P
#define HAL_I586_MMU_PDE_FLAG_RW HAL_I586_MMU_COMMON_FLAG_RW
#define HAL_I586_MMU_PDE_FLAG_US HAL_I586_MMU_COMMON_FLAG_US
#define HAL_I586_MMU_PDE_FLAG_PWT HAL_I586_MMU_COMMON_FLAG_PWT
#define HAL_I586_MMU_PDE_FLAG_PCD HAL_I586_MMU_COMMON_FLAG_PCD
#define HAL_I586_MMU_PDE_FLAG_A HAL_I586_MMU_COMMON_FLAG_A
#define HAL_I586_MMU_PDE_FLAG_D HAL_I586_MMU_COMMON_FLAG_D
#define HAL_I586_MMU_PDE_FLAG_PS (1 << 7)
#define HAL_I586_MMU_PDE_FLAG_G HAL_I586_MMU_COMMON_FLAG_G

#define HAL_I586_MMU_PTE_FLAG_P HAL_I586_MMU_COMMON_FLAG_P
#define HAL_I586_MMU_PTE_FLAG_RW HAL_I586_MMU_COMMON_FLAG_RW
#define HAL_I586_MMU_PTE_FLAG_US HAL_I586_MMU_COMMON_FLAG_US
#define HAL_I586_MMU_PTE_FLAG_PWT HAL_I586_MMU_COMMON_FLAG_PWT
#define HAL_I586_MMU_PTE_FLAG_PCD HAL_I586_MMU_COMMON_FLAG_PCD
#define HAL_I586_MMU_PTE_FLAG_A HAL_I586_MMU_COMMON_FLAG_A
#define HAL_I586_MMU_PTE_FLAG_D HAL_I586_MMU_COMMON_FLAG_D
#define HAL_I586_MMU_PTE_FLAG_PAT (1 << 7)
#define HAL_I586_MMU_PTE_FLAG_G HAL_I586_MMU_COMMON_FLAG_G

#define HAL_I586_MMU_PAGE_SIZE 4096
#define HAL_I586_MMU_ENTRY_SIZE 4
#define HAL_I586_MMU_ENTRY_COUNT 1024

#define HAL_I586_MMU_KERNEL_PDE_START 768
#define HAL_I586_MMU_KERNEL_PDE_COUNT (HAL_I586_MMU_ENTRY_COUNT - HAL_I586_MMU_KERNEL_PDE_START - 1)

#define HAL_I586_MMU_SCRATCH_PDE (HAL_I586_MMU_KERNEL_PDE_START + HAL_I586_MMU_KERNEL_PDE_COUNT - 1)
#define HAL_I586_MMU_SCRATCH_PTE (HAL_I586_MMU_ENTRY_COUNT - 1)

#define HAL_I586_MMU_MAX_MEMORY_PER_PTE HAL_I586_MMU_PAGE_SIZE
#define HAL_I586_MMU_MAX_MEMORY_PER_PDE (HAL_I586_MMU_MAX_MEMORY_PER_PTE * HAL_I586_MMU_ENTRY_COUNT)
#define HAL_I586_MMU_KERNEL_AREA_SIZE (HAL_I586_MMU_MAX_MEMORY_PER_PDE * HAL_I586_MMU_KERNEL_PDE_COUNT)

/* PDE for recursive mapping the PD itself */
#define HAL_I586_MMU_PAGEDIR_PDE (HAL_I586_MMU_ENTRY_COUNT - 1)

#define HAL_I586_EFLAGS_IF (1 << 9)

/*******************************************************************************
 * Below are only applicable to C
 ******************************************************************************/

#ifndef YJKERNEL_ASMFILE
#include <kernel/kernel.h>
#include <stdint.h>

/* hal_i586_gdt ***************************************************************/
void hal_i586_gdt_init(void);
void hal_i586_gdt_load(void);
void hal_i586_gdt_set_esp0(uint8_t *esp0_stack);
void hal_i586_reload_selectors(void);

extern const uint16_t hal_i586_gdt_kernel_cs;
extern const uint16_t hal_i586_gdt_kernel_ds;
extern const uint16_t hal_i586_gdt_user_cs;
extern const uint16_t hal_i586_gdt_user_ds;

/* hal_i586_idt ***************************************************************/
#define HAL_I586_ESP0_STACK_SIZE 4096

void hal_i586_idt_init(void);
void hal_i586_idt_load(void);

/* hal_i586_mmu ***************************************************************/
void hal_i586_mmu_write_protect_kernel_text(void);
void hal_i586_mmu_write_protect_after_early_init(void);
void hal_i586_mmu_init(void);

/* hal_i586_multiboot *********************************************************/
void hal_i586_multiboot_parse(PHYS_PTR mb_info_addr);

/* hal_i586_pic ***************************************************************/
typedef void (*HAL_I586_IRQ_HANDLER)(int irq_num);

void hal_i586_pic_send_eoi(int irq);
bool hal_i586_pic_is_irq_masked(int irq);
void hal_i586_pic_mask_irq(int irq);
void hal_i586_pic_unmask_irq(int irq);
void hal_i586_pic_init(void);
RESULT hal_i586_pic_register_irq_handler(int irq_num, HAL_I586_IRQ_HANDLER handler);

/* hal_i586_pit ***************************************************************/
void hal_i586_pit_init();

/* hal_i586_trap **************************************************************/
struct hal_trap_frame {
    uint32_t gs;
    uint32_t fs;
    uint32_t es;
    uint32_t ds;
    uint32_t edi;
    uint32_t esi;
    uint32_t ebp;
    /*
     * This is only included as part of PUSHAD doing its thing.
     * It does not actually represent the original ESP value before servicing the interrupt/exception.
     */
    uint32_t _esp_useless;
    uint32_t ebx;
    uint32_t edx;
    uint32_t ecx;
    uint32_t eax;
    uint32_t err_code;
    uint32_t eip;
    uint32_t cs;
    uint32_t eflags;
    /* Only valid if CS != 0. Do NOT access when CS == 0 */
    uint32_t esp_usermode;
    uint32_t ss_usermode;
} __attribute__((aligned(4)));

void hal_i586_trap_init(void);

/* Misc ************************************************************************/
uint32_t hal_i586_get_eflags(void);
void hal_i586_rdtsc(uint32_t *high_out, uint32_t *low_out);
void hal_i586_reload_cr3(void);
uint32_t hal_i586_read_cr0(void);
uint32_t hal_i586_read_cr2(void);

#endif
#endif

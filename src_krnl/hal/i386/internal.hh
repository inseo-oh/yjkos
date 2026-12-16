/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

#ifndef YJKERNEL_HAL_INTERNAL_HH__
#define YJKERNEL_HAL_INTERNAL_HH__


#define HAL_I386_MMU_COMMON_FLAG_P (1U << 0)
#define HAL_I386_MMU_COMMON_FLAG_RW (1U << 1)
#define HAL_I386_MMU_COMMON_FLAG_US (1U << 2)
#define HAL_I386_MMU_COMMON_FLAG_PWT (1U << 3)
#define HAL_I386_MMU_COMMON_FLAG_A (1U << 5)
#define HAL_I386_MMU_COMMON_FLAG_D (1U << 6)
#define HAL_I386_MMU_COMMON_FLAG_G (1U << 8)

#define HAL_I386_MMU_PDE_FLAG_P HAL_I386_MMU_COMMON_FLAG_P
#define HAL_I386_MMU_PDE_FLAG_RW HAL_I386_MMU_COMMON_FLAG_RW
#define HAL_I386_MMU_PDE_FLAG_US HAL_I386_MMU_COMMON_FLAG_US
#define HAL_I386_MMU_PDE_FLAG_PWT HAL_I386_MMU_COMMON_FLAG_PWT
#define HAL_I386_MMU_PDE_FLAG_A HAL_I386_MMU_COMMON_FLAG_A
#define HAL_I386_MMU_PDE_FLAG_D HAL_I386_MMU_COMMON_FLAG_D
#define HAL_I386_MMU_PDE_FLAG_PS (1 << 7)
#define HAL_I386_MMU_PDE_FLAG_G HAL_I386_MMU_COMMON_FLAG_G

#define HAL_I386_MMU_PTE_FLAG_P HAL_I386_MMU_COMMON_FLAG_P
#define HAL_I386_MMU_PTE_FLAG_RW HAL_I386_MMU_COMMON_FLAG_RW
#define HAL_I386_MMU_PTE_FLAG_US HAL_I386_MMU_COMMON_FLAG_US
#define HAL_I386_MMU_PTE_FLAG_PWT HAL_I386_MMU_COMMON_FLAG_PWT
#define HAL_I386_MMU_PTE_FLAG_A HAL_I386_MMU_COMMON_FLAG_A
#define HAL_I386_MMU_PTE_FLAG_D HAL_I386_MMU_COMMON_FLAG_D
#define HAL_I386_MMU_PTE_FLAG_PAT (1 << 7)
#define HAL_I386_MMU_PTE_FLAG_G HAL_I386_MMU_COMMON_FLAG_G

#define HAL_I386_MMU_PAGE_SIZE 4096
#define HAL_I386_MMU_ENTRY_SIZE 4
#define HAL_I386_MMU_ENTRY_COUNT 1024

#define HAL_I386_MMU_KERNEL_PDE_START 768
#define HAL_I386_MMU_KERNEL_PDE_COUNT (HAL_I386_MMU_ENTRY_COUNT - HAL_I386_MMU_KERNEL_PDE_START - 1)
#define HAL_I386_MMU_KERNEL_BOOTSTRAP_PDE_COUNT 1

#define HAL_I386_MMU_SCRATCH_PDE (HAL_I386_MMU_KERNEL_PDE_START + HAL_I386_MMU_KERNEL_PDE_COUNT - 1)
#define HAL_I386_MMU_SCRATCH_PTE (HAL_I386_MMU_ENTRY_COUNT - 1)

#define HAL_I386_MMU_MAX_MEM_PER_PTE HAL_I386_MMU_PAGE_SIZE
#define HAL_I386_MMU_MAX_MEM_PER_PDE (HAL_I386_MMU_MAX_MEM_PER_PTE * HAL_I386_MMU_ENTRY_COUNT)
#define HAL_I386_MMU_KERNEL_AREA_SIZE (HAL_I386_MMU_MAX_MEM_PER_PDE * HAL_I386_MMU_KERNEL_PDE_COUNT)

/* PDE for recursive mapping the PD itself */
#define HAL_I386_MMU_PAGEDIR_PDE (HAL_I386_MMU_ENTRY_COUNT - 1)

#define HAL_I386_EFLAGS_IF (1 << 9)



#ifndef YJKERNEL_ASMFILE
#include <kernel/phys.hh>
#include <kernel/result.hh>
#include <stdint.h>

namespace krnl {

namespace hal {

/* hal_i386_gdt ***************************************************************/

void i386_gdt_init(void);
void i386_gdt_load(void);

void i386_gdt_set_esp0(uint8_t *esp0_stack);

void i386_gdt_reload_selectors(void);

extern "C" const uint16_t hal_i386_gdt_kernel_cs;
extern "C" const uint16_t hal_i386_gdt_kernel_ds;
extern "C" const uint16_t hal_i386_gdt_user_cs;
extern "C" const uint16_t hal_i386_gdt_user_ds;

/* hal_i386_idt ***************************************************************/

#define HAL_I386_ESP0_STACK_SIZE 4096

void i386_idt_init(void);
void i386_idt_load(void);

/* hal_i386_mmu ***************************************************************/

void i386_mmu_init(void);

/* hal_i386_pic ***************************************************************/

typedef void(HAL_I386_IRQ_HANDLER)(int irq_num);

void i386_pic_send_eoi(int irq);

bool i386_pic_is_irq_masked(int irq);

void i386_pic_mask_irq(int irq);

void i386_pic_unmask_irq(int irq);

void i386_pic_init(void);

krnl::RESULT i386_pic_register_irq_handler(int irq_num, HAL_I386_IRQ_HANDLER *handler);

/* hal_i386_pit ***************************************************************/

void i386_pit_init();

/* hal_i386_trap **************************************************************/


struct TRAP_FRAME {
    uint32_t gs;
    uint32_t fs;
    uint32_t es;
    uint32_t ds;
    uint32_t edi;
    uint32_t esi;
    uint32_t ebp;
    uint32_t _esp_useless;
    uint32_t ebx;
    uint32_t edx;
    uint32_t ecx;
    uint32_t eax;
    uint32_t error_code;
    uint32_t eip;
    uint32_t cs;
    uint32_t eflags;

    /* Valid only when the trap originated from user mode. */
    uint32_t esp_usermode;
    uint32_t ss_usermode;
} __attribute__((aligned(4)));

void i386_trap_init(void);

/* Misc ************************************************************************/

uint32_t i386_cpu_get_eflags(void);

uint32_t i386_cpu_read_cr0(void);

uint32_t i386_cpu_read_cr2(void);

void i386_cpu_load_cr3(uint32_t cr3);

} // namespace hal

} // namespace krnl

#endif
#endif

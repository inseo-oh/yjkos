/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

/**
 * @file
 * i386 HAL interfaces for processor state, interrupts, and memory management.
 */
#ifndef YJKERNEL_HAL_INTERNAL_HH__
#define YJKERNEL_HAL_INTERNAL_HH__

/** @cond INTERNAL */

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

#define HAL_I386_MMU_SCRATCH_PDE (HAL_I386_MMU_KERNEL_PDE_START + HAL_I386_MMU_KERNEL_PDE_COUNT - 1)
#define HAL_I386_MMU_SCRATCH_PTE (HAL_I386_MMU_ENTRY_COUNT - 1)

#define HAL_I386_MMU_MAX_MEMORY_PER_PTE HAL_I386_MMU_PAGE_SIZE
#define HAL_I386_MMU_MAX_MEMORY_PER_PDE (HAL_I386_MMU_MAX_MEMORY_PER_PTE * HAL_I386_MMU_ENTRY_COUNT)
#define HAL_I386_MMU_KERNEL_AREA_SIZE (HAL_I386_MMU_MAX_MEMORY_PER_PDE * HAL_I386_MMU_KERNEL_PDE_COUNT)

/* PDE for recursive mapping the PD itself */
#define HAL_I386_MMU_PAGEDIR_PDE (HAL_I386_MMU_ENTRY_COUNT - 1)

#define HAL_I386_EFLAGS_IF (1 << 9)

/** @endcond */

/*******************************************************************************
 * Below are only applicable to C
 ******************************************************************************/

#ifndef YJKERNEL_ASMFILE
#include <kernel/kernel.hh>
#include <stdint.h>

/* hal_i386_gdt ***************************************************************/

/** Initializes the global descriptor table and task-state segment. */
namespace krnl { namespace hal { namespace i386 { namespace gdt {
void init(void);
}}}}
/** Loads the global descriptor table. */
namespace krnl { namespace hal { namespace i386 { namespace gdt {
void load(void);
}}}}

/**
 * Sets the kernel stack used when the processor enters from user mode.
 * @param esp0_stack Base address of a 16-byte-aligned kernel stack.
 */
namespace krnl { namespace hal { namespace i386 { namespace gdt {
void set_esp0(uint8_t *esp0_stack);
}}}}

/** Reloads the code, data, and task-state segment selectors. */
namespace krnl { namespace hal { namespace i386 { namespace gdt {
void reload_selectors(void);
}}}}

/** Kernel code segment selector. */
namespace krnl { namespace hal { namespace i386 { namespace gdt {
extern const uint16_t kernel_cs;
}}}}
/** Kernel data segment selector. */
namespace krnl { namespace hal { namespace i386 { namespace gdt {
extern const uint16_t kernel_ds;
}}}}
/** User code segment selector. */
namespace krnl { namespace hal { namespace i386 { namespace gdt {
extern const uint16_t user_cs;
}}}}
/** User data segment selector. */
extern const uint16_t hal_i386_gdt_user_ds;

/* hal_i386_idt ***************************************************************/

/** Size of the kernel stack used for privilege transitions, in bytes. */
#define HAL_I386_ESP0_STACK_SIZE 4096

/** Initializes the interrupt descriptor table. */
namespace krnl { namespace hal { namespace i386 { namespace idt {
void init(void);
}}}}
/** Loads the interrupt descriptor table. */
namespace krnl { namespace hal { namespace i386 { namespace idt {
void load(void);
}}}}

/* hal_i386_mmu ***************************************************************/

/** Initializes the i386 memory-management unit. */
namespace krnl { namespace hal { namespace i386 { namespace mmu {
void init(void);
}}}}

/* hal_i386_multiboot *********************************************************/

/**
 * Parses bootloader information and registers the available physical memory.
 * @param mb_info_addr Physical address of the Multiboot information structure.
 */
namespace krnl { namespace hal { namespace i386 { namespace multiboot {
void parse(PHYS_PTR mb_info_addr);
}}}}

/* hal_i386_pic ***************************************************************/

/**
 * Function called when a programmable interrupt controller IRQ occurs.
 * @param irq_num IRQ line that triggered the handler.
 */
typedef void(HAL_I386_IRQ_HANDLER)(int irq_num);

/**
 * Sends an end-of-interrupt signal for an IRQ.
 * @param irq IRQ line that has been serviced.
 */
namespace krnl { namespace hal { namespace i386 { namespace pic {
void send_eoi(int irq);
}}}}

/**
 * Checks whether an IRQ is masked.
 * @param irq IRQ line to check, from 0 through 15.
 * @return true if the IRQ is masked; otherwise, false.
 */
namespace krnl { namespace hal { namespace i386 { namespace pic {
bool is_irq_masked(int irq);
}}}}

/**
 * Masks an IRQ so the PIC does not deliver it.
 * @param irq IRQ line to mask, from 0 through 15.
 */
namespace krnl { namespace hal { namespace i386 { namespace pic {
void mask_irq(int irq);
}}}}

/**
 * Unmasks an IRQ so the PIC can deliver it.
 * @param irq IRQ line to unmask, from 0 through 15.
 */
namespace krnl { namespace hal { namespace i386 { namespace pic {
void unmask_irq(int irq);
}}}}

/** Initializes the master and slave programmable interrupt controllers. */
namespace krnl { namespace hal { namespace i386 { namespace pic {
void init(void);
}}}}

/**
 * Registers a handler for an IRQ.
 * @param irq_num IRQ number, from 0 through 15.
 * @param handler Function to call when the IRQ occurs.
 * @return RESULT_OK on success; otherwise, an error code.
 */
namespace krnl { namespace hal { namespace i386 { namespace pic {
RESULT register_irq_handler(int irq_num, HAL_I386_IRQ_HANDLER *handler);
}}}}

/* hal_i386_pit ***************************************************************/

/** Initializes the programmable interval timer. */
namespace krnl { namespace hal { namespace i386 { namespace pit {
void init();
}}}}

/* hal_i386_trap **************************************************************/

/** @cond INTERNAL */
/** Register state saved when a 32-bit x86 trap occurs. */
struct hal_trap_frame {
    uint32_t gs;  /**< GS register value. */
    uint32_t fs;  /**< FS register value. */
    uint32_t es;  /**< ES register value. */
    uint32_t ds;  /**< DS register value. */
    uint32_t edi; /**< EDI register value. */
    uint32_t esi; /**< ESI register value. */
    uint32_t ebp; /**< EBP register value. */
    /** Saved stack slot; this is not the ESP value from before the trap. */
    uint32_t _esp_useless;
    uint32_t ebx;      /**< EBX register value. */
    uint32_t edx;      /**< EDX register value. */
    uint32_t ecx;      /**< ECX register value. */
    uint32_t eax;      /**< EAX register value. */
    uint32_t err_code; /**< Trap error code, when provided by the processor. */
    uint32_t eip;      /**< Instruction pointer at the time of the trap. */
    uint32_t cs;       /**< Code segment selector at the time of the trap. */
    uint32_t eflags;   /**< Flags register value at the time of the trap. */

    /* Valid only when the trap originated from user mode. */
    uint32_t esp_usermode; /**< User-mode stack pointer, when saved. */
    uint32_t ss_usermode;  /**< User-mode stack segment selector, when saved. */
} __attribute__((aligned(4)));
/** @endcond */

/** Registers the i386 trap handlers. */
namespace krnl { namespace hal { namespace i386 { namespace trap {
void init(void);
}}}}

/* Misc ************************************************************************/

/** @return Current EFLAGS register value. */
namespace krnl { namespace hal { namespace i386 { namespace cpu {
uint32_t get_eflags(void);
}}}}

/** @return Current CR0 register value. */
namespace krnl { namespace hal { namespace i386 { namespace cpu {
uint32_t read_cr0(void);
}}}}

/** @return Current CR2 register value, which contains the faulting linear address after a page fault. */
namespace krnl { namespace hal { namespace i386 { namespace cpu {
uint32_t read_cr2(void);
}}}}

/**
 * Loads new value to CR3 register.
 * @param cr3 New CR3 value.
 */
namespace krnl { namespace hal { namespace i386 { namespace cpu {
void load_cr3(uint32_t cr3);
}}}}

#endif
#endif

/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

/** @file */
#ifndef YJKERNEL_KERNEL_HAL_H__
#define YJKERNEL_KERNEL_HAL_H__
#include <kernel/mem/vmmflag.hh>
#include <kernel/phys.hh>
#include <kernel/result.hh>
#include <kernel/syscall.hh>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

namespace krnl {

namespace hal {

/** Opaque processor trap frame type. */
struct trap_frame;
/** Opaque processor trap frame. */
typedef trap_frame TRAP_FRAME;

/** I/O port address. */
typedef uint16_t PORT_ADDR;

/** Hardware-specific address space information. */
typedef struct addrspace ADDRSPACE;

/** Hardware serial port configuration. */
typedef struct {
    long master_clock;   /**< Master clock of the serial port. */
    PORT_ADDR base_addr; /**< Base port address of the serial port. */
} SERIAL;

/** Hardware-specific thread context. */
typedef struct thread_context THREAD;

/* hal_console ****************************************************************/

/**
 * Writes a character to the console.
 * @param chr Character to write.
 */
void console_write(int chr);
/**
 * Reads a character from the console.
 * @note This is a blocking call.
 * @return Character read from the console.
 */
int console_read(void);

/* hal_io *********************************************************************/

/**
 * Writes an 8-bit value to a hardware I/O port.
 * @param port Address of the I/O port.
 * @param val Value to write.
 */
void io_out8(PORT_ADDR port, uint8_t val);

/**
 * Writes a 16-bit value to a hardware I/O port.
 * @param port Address of the I/O port.
 * @param val Value to write.
 */
void io_out16(PORT_ADDR port, uint16_t val);

/**
 * Writes a 32-bit value to a hardware I/O port.
 * @param port Address of the I/O port.
 * @param val Value to write.
 */
void io_out32(PORT_ADDR port, uint32_t val);

/**
 * Reads an 8-bit value from a hardware I/O port.
 * @param port Address of the I/O port.
 * @return Value read from the I/O port.
 */
uint8_t io_in8(PORT_ADDR port);

/**
 * Reads a 16-bit value from a hardware I/O port.
 * @param port Address of the I/O port.
 * @return Value read from the I/O port.
 */
uint16_t io_in16(PORT_ADDR port);

/**
 * Reads a 32-bit value from a hardware I/O port.
 * @param port Address of the I/O port.
 * @return Value read from the I/O port.
 */
uint32_t io_in32(PORT_ADDR port);

/**
 * Reads a sequence of 16-bit values from an I/O port.
 * @param port Address of the I/O port.
 * @param buf Buffer to read values into. The buffer must hold `len` 16-bit values.
 * @param len Number of 16-bit values to read.
 */
void io_in16_rep(PORT_ADDR port, void *buf, size_t len);

/* hal_mmu ********************************************************************/

/** Page size used by the hardware. */
extern long mmu_page_size;

/**
 * @return Fixed address reserved for scratch mappings. The page can be mapped
 *         without allocating additional memory.
 */
void *mmu_scratch_map_base(void);
/** @return Start address of the kernel virtual memory allocation range. */
void *mmu_kernel_vm_start(void);
/** @return Exclusive end address of the kernel virtual memory allocation range. */
void *mmu_kernel_vm_end(void);
/** @return Base address of the kernel virtual address space. */
void *mmu_kernel_space_base(void);

/**
 * Checks whether a virtual address can be translated with the requested access.
 * This function does not trigger a hardware page fault.
 * @param ptr_out Output parameter that receives the physical address on success.
 *                The value is undefined if the operation fails.
 * @param virt_ptr Virtual address to translate.
 * @param flags Access flags to check, such as write or user access.
 * @return krnl::RESULT_OK on success; otherwise, an error code.
 */
krnl::RESULT mmu_emulate(krnl::PHYS_PTR *ptr_out, void *virt_ptr, krnl::VMM_MAP_FLAGS flags);

/**
 * Translates a virtual address to a physical address without checking access permissions.
 * @param ptr_out Output parameter that receives the physical address on success.
 *                The value is undefined if the operation fails.
 * @param virt_ptr Virtual address to translate.
 * @return krnl::RESULT_OK on success; otherwise, an error code.
 */
krnl::RESULT mmu_virtual_to_physical(krnl::PHYS_PTR *ptr_out, void *virt_ptr);

/**
 * Maps physical pages to a virtual address range.
 * @param virt_base Start of the virtual address range.
 * @param phys_base Start of the physical address range.
 * @param page_count Number of pages to map, starting at `virt_base` and `phys_base`.
 * @param flags Permission and option flags for the mapping.
 * @return krnl::RESULT_OK on success; otherwise, an error code.
 */
krnl::RESULT mmu_map(void *virt_base, krnl::PHYS_PTR phys_base, long page_count, krnl::VMM_MAP_FLAGS flags);

/**
 * Changes the permissions and options for a virtual address range.
 * @param virt_base Start of the virtual address range.
 * @param page_count Number of pages to update, starting at `virt_base`.
 * @param flags New permission and option flags for the mapping.
 * @return krnl::RESULT_OK on success; otherwise, an error code.
 */
krnl::RESULT mmu_remap(void *virt_base, long page_count, krnl::VMM_MAP_FLAGS flags);

/**
 * Unmaps a virtual address range.
 * @warning Ensure that no code is using any page in the range before unmapping it.
 * @param virt_base Start of the virtual address range.
 * @param page_count Number of pages to unmap, starting at `virt_base`.
 * @return krnl::RESULT_OK on success; otherwise, an error code.
 */
krnl::RESULT mmu_unmap(void *virt_base, long page_count);

/**
 * Maps a physical page at the address returned by krnl::hal::mmu_scratch_map_base().
 * @param phys_base Physical base address.
 */
void mmu_scratch_map(krnl::PHYS_PTR phys_base);

/**
 * Creates a new address space.
 * @param addrspace_out Output parameter that receives the new address space.
 *                      The value is undefined if the operation fails.
 * @param base Start address of the virtual memory region.
 * @param page_count Number of pages for the virtual memory region.
 * @param is_user Whether this address space describes user memory.
 * @return krnl::RESULT_OK on success; otherwise, an error code.
 */
krnl::RESULT mmu_create_addrspace(ADDRSPACE **addrspace_out, void *base, long page_count, bool is_user);

/**
 * Deletes an address space.
 * @param self Address space to delete.
 */
void mmu_delete_addrspace(ADDRSPACE *self);

/**
 * Copies the current user-mode MMU page tables to an address space.
 * @param self Address space that receives the current page tables.
 */
void mmu_snapshot_current_to_addrspace(ADDRSPACE *self);
/**
 * Replaces the current user-mode MMU page tables with the contents of an address space.
 * @param self Address space that contains the page tables to load.
 */
void mmu_load_from_addrspace(ADDRSPACE const *self);

/* system_reboot **************************************************************/

/** Reboots the computer. */
void system_reboot(void);

/* hal_serial *****************************************************************/

/**
 * Runs loopback test on the serial port.
 * @param self Serial port to test.
 * @return krnl::RESULT_OK on success; otherwise, an error code.
 */
krnl::RESULT serial_try_run_loopback_test(SERIAL const *self);

/**
 * Initializes the serial port and configures it to use the specified baud rate.
 * @param self Serial port to initialize.
 * @param baud_rate Baud rate to use.
 */
void serial_init(SERIAL *self, long baud_rate);

/**
 * Writes a byte to the serial port.
 * @param self Serial port to write to.
 * @param byte Byte to write.
 */
void serial_write_byte(SERIAL *self, int byte);

/**
 * Reads a byte from the serial port.
 * @param self Serial port to read from.
 * @return Byte read from the serial port.
 */
int serial_read_byte(SERIAL *self);

/* hal_trap *******************************************************************/

/**
 * Displays a trap frame for diagnostics.
 * @param frame Trap frame to display.
 */
void trap_dump_frame(krnl::hal::TRAP_FRAME const *frame);

/* hal_stacktrace **************************************************************/

/**
 * Displays a stack trace using the specified trap frame.
 * @param frame Trap frame to use when generating the stack trace.
 */
void stacktrace_for_trap_frame(krnl::hal::TRAP_FRAME const *frame);

/** Displays a stack trace using the current stack pointer. */
void stacktrace_for_current(void);

/* hal_syscall ****************************************************************/

/** Trap number used for system calls. */
extern uint32_t syscall_trap_number;

/**
 * Unpacks system call input from a krnl::hal::TRAP_FRAME.
 * @param input_out Output structure that receives the unpacked system call input.
 * @param frame Trap frame to unpack.
 */
void syscall_unpack_input(krnl::SYSCALL_INPUT *input_out, krnl::hal::TRAP_FRAME const *frame);

/**
 * Prepares a system call return by writing the result to a krnl::hal::TRAP_FRAME.
 * @param frame_out Trap frame to prepare.
 * @param result Result code to write.
 */
void syscall_prepare_return(krnl::hal::TRAP_FRAME *frame_out, uint32_t result);

/* thread *********************************************************************/

/**
 * Creates a new thread context.
 * @param thread_out Output parameter that receives the new thread.
 *                   The value is undefined if the operation fails.
 * @param init_stack_base Base address of the initial stack, or NULL to use the kernel stack.
 * @param init_stack_size Size of the initial stack, or 0 to use the kernel stack.
 * @param entry Entry point of the thread.
 * @param data Value passed to `entry` when it is called.
 * @param is_user Whether the thread runs in user mode.
 * @return krnl::RESULT_OK on success; otherwise, an error code.
 */
krnl::RESULT thread_create(THREAD **thread_out, uint32_t *init_stack_base, long init_stack_size, void (*entry)(void *), void *data, bool is_user);

/**
 * Deletes a thread context.
 * @param self Thread to delete.
 */
void thread_destroy(THREAD *self);

/**
 * Switches context from one thread context to another.
 * @param from Thread to switch from.
 * @param to Thread to switch to.
 */
void thread_switch_to(THREAD *from, THREAD *to);

/* PIC ************************************************************************/

/**
 * Returns and clears pending IRQs selected by `irq_mask`.
 * @param irq_mask Bit N selects IRQ line N, for IRQ lines 0 through 15.
 * @return Bits set for selected IRQ lines that were pending.
 */
uint32_t pic_poll_irq(uint32_t irq_mask);

/* Misc ***********************************************************************/

/** Disables interrupts. */
void cpu_cli(void);
/** Enables interrupts. */
void cpu_sti(void);
/** @return Whether interrupts are enabled. */
bool cpu_is_irq_enabled(void);
/** Halts execution until an interrupt occurs. */
void cpu_hlt(void);
/** Invalidates entire TLB. */
void cpu_flush_tlb(void);

} // namespace hal

} // namespace krnl

/** Enters critical section by disabling interrupts. Must be paired with leave_critical_section(). */
#define enter_critical_section()                                   \
    bool crit_irq_saved_state__ = krnl::hal::cpu_is_irq_enabled(); \
    krnl::hal::cpu_cli();

/** Leaves critical section by restoring interrupts to previous state. Must be paired with enter_critical_section(). */
#define leave_critical_section()  \
    if (crit_irq_saved_state__) { \
        krnl::hal::cpu_sti();     \
    }

#endif

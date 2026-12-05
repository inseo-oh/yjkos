/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

/** @file */
#ifndef YJKERNEL_KERNEL_HAL_H__
#define YJKERNEL_KERNEL_HAL_H__
#include <kernel/kernel.hh>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* hal_console ****************************************************************/

/**
 * Writes a character to the console.
 * @param chr Character to write.
 */
namespace krnl { namespace hal { namespace console {
void write(int chr);
}}}
/**
 * Reads a character from the console.
 * @note This is a blocking call.
 * @return Character read from the console.
 */
namespace krnl { namespace hal { namespace console {
int read(void);
}}}

/* hal_io *********************************************************************/

/** I/O port address. */
typedef uint16_t HAL_PORT_ADDR;

/**
 * Writes an 8-bit value to a hardware I/O port.
 * @param port Address of the I/O port.
 * @param val Value to write.
 */
namespace krnl { namespace hal { namespace io {
void out8(HAL_PORT_ADDR port, uint8_t val);
}}}

/**
 * Writes a 16-bit value to a hardware I/O port.
 * @param port Address of the I/O port.
 * @param val Value to write.
 */
namespace krnl { namespace hal { namespace io {
void out16(HAL_PORT_ADDR port, uint16_t val);
}}}

/**
 * Writes a 32-bit value to a hardware I/O port.
 * @param port Address of the I/O port.
 * @param val Value to write.
 */
namespace krnl { namespace hal { namespace io {
void out32(HAL_PORT_ADDR port, uint32_t val);
}}}

/**
 * Reads an 8-bit value from a hardware I/O port.
 * @param port Address of the I/O port.
 * @return Value read from the I/O port.
 */
namespace krnl { namespace hal { namespace io {
uint8_t in8(HAL_PORT_ADDR port);
}}}

/**
 * Reads a 16-bit value from a hardware I/O port.
 * @param port Address of the I/O port.
 * @return Value read from the I/O port.
 */
namespace krnl { namespace hal { namespace io {
uint16_t in16(HAL_PORT_ADDR port);
}}}

/**
 * Reads a 32-bit value from a hardware I/O port.
 * @param port Address of the I/O port.
 * @return Value read from the I/O port.
 */
namespace krnl { namespace hal { namespace io {
uint32_t in32(HAL_PORT_ADDR port);
}}}

/**
 * Reads a sequence of 16-bit values from an I/O port.
 * @param port Address of the I/O port.
 * @param buf Buffer to read values into. The buffer must hold `len` 16-bit values.
 * @param len Number of 16-bit values to read.
 */
namespace krnl { namespace hal { namespace io {
void in16_rep(HAL_PORT_ADDR port, void *buf, size_t len);
}}}

/* hal_mmu ********************************************************************/

/** Page size used by the hardware. */
namespace krnl { namespace hal { namespace mmu {
extern long page_size;
}}}

/**
 * @return Fixed address reserved for scratch mappings. The page can be mapped
 *         without allocating additional memory.
 */
namespace krnl { namespace hal { namespace mmu {
void *scratch_map_base(void);
}}}
/** @return Start address of the kernel virtual memory allocation range. */
namespace krnl { namespace hal { namespace mmu {
void *kernel_vm_start(void);
}}}
/** @return Exclusive end address of the kernel virtual memory allocation range. */
namespace krnl { namespace hal { namespace mmu {
void *kernel_vm_end(void);
}}}
/** @return Base address of the kernel virtual address space. */
namespace krnl { namespace hal { namespace mmu {
void *kernel_space_base(void);
}}}

/**
 * Checks whether a virtual address can be translated with the requested access.
 * This function does not trigger a hardware page fault.
 * @param ptr_out Output parameter that receives the physical address on success.
 *                The value is undefined if the operation fails.
 * @param virt_ptr Virtual address to translate.
 * @param flags Access flags to check, such as write or user access.
 * @return RESULT_OK on success; otherwise, an error code.
 */
namespace krnl { namespace hal { namespace mmu {
RESULT emulate(PHYS_PTR *ptr_out, void *virt_ptr, VMM_MAP_FLAGS flags);
}}}

/**
 * Translates a virtual address to a physical address without checking access permissions.
 * @param ptr_out Output parameter that receives the physical address on success.
 *                The value is undefined if the operation fails.
 * @param virt_ptr Virtual address to translate.
 * @return RESULT_OK on success; otherwise, an error code.
 */
namespace krnl { namespace hal { namespace mmu {
RESULT virtual_to_physical(PHYS_PTR *ptr_out, void *virt_ptr);
}}}

/**
 * Maps physical pages to a virtual address range.
 * @param virt_base Start of the virtual address range.
 * @param phys_base Start of the physical address range.
 * @param page_count Number of pages to map, starting at `virt_base` and `phys_base`.
 * @param flags Permission and option flags for the mapping.
 * @return RESULT_OK on success; otherwise, an error code.
 */
namespace krnl { namespace hal { namespace mmu {
RESULT map(void *virt_base, PHYS_PTR phys_base, long page_count, VMM_MAP_FLAGS flags);
}}}

/**
 * Changes the permissions and options for a virtual address range.
 * @param virt_base Start of the virtual address range.
 * @param page_count Number of pages to update, starting at `virt_base`.
 * @param flags New permission and option flags for the mapping.
 * @return RESULT_OK on success; otherwise, an error code.
 */
namespace krnl { namespace hal { namespace mmu {
RESULT remap(void *virt_base, long page_count, VMM_MAP_FLAGS flags);
}}}

/**
 * Unmaps a virtual address range.
 * @warning Ensure that no code is using any page in the range before unmapping it.
 * @param virt_base Start of the virtual address range.
 * @param page_count Number of pages to unmap, starting at `virt_base`.
 * @return RESULT_OK on success; otherwise, an error code.
 */
namespace krnl { namespace hal { namespace mmu {
RESULT unmap(void *virt_base, long page_count);
}}}

/**
 * Maps a physical page at the address returned by krnl::hal::mmu::scratch_map_base().
 * @param phys_base Physical base address.
 */
namespace krnl { namespace hal { namespace mmu {
void scratch_map(PHYS_PTR phys_base);
}}}

/** Hardware-specific address space information. */
typedef struct hal_addrspace HAL_ADDRSPACE;

/**
 * Creates a new HAL_ADDRSPACE.
 * @param addrspace_out Output parameter that receives the new address space.
 *                      The value is undefined if the operation fails.
 * @param base Start address of the virtual memory region.
 * @param page_count Number of pages for the virtual memory region.
 * @param is_user Whether this address space describes user memory.
 * @return RESULT_OK on success; otherwise, an error code.
 */
namespace krnl { namespace hal { namespace mmu {
RESULT create_addrspace(HAL_ADDRSPACE **addrspace_out, void *base, long page_count, bool is_user);
}}}

/**
 * Deletes a HAL_ADDRSPACE.
 * @param self Address space to delete.
 */
namespace krnl { namespace hal { namespace mmu {
void delete_addrspace(HAL_ADDRSPACE *self);
}}}

/**
 * Copies the current user-mode MMU page tables to a HAL_ADDRSPACE.
 * @param self Address space that receives the current page tables.
 */
namespace krnl { namespace hal { namespace mmu {
void snapshot_current_to_addrspace(HAL_ADDRSPACE *self);
}}}
/**
 * Replaces the current user-mode MMU page tables with the contents of a HAL_ADDRSPACE.
 * @param self Address space that contains the page tables to load.
 */
namespace krnl { namespace hal { namespace mmu {
void load_from_addrspace(HAL_ADDRSPACE const *self);
}}}

/* krnl::hal::system::reboot *****************************************************************/

/** Reboots the computer. */
namespace krnl { namespace hal { namespace system {
void reboot(void);
}}}

/* hal_serial *****************************************************************/

/** Hardware serial port configuration. */
typedef struct {
    long master_clock;       /**< Master clock of the serial port. */
    HAL_PORT_ADDR base_addr; /**< Base port address of the serial port. */
} HAL_SERIAL;

/**
 * Runs loopback test on the serial port.
 * @param self Serial port to test.
 * @return RESULT_OK on success; otherwise, an error code.
 */
namespace krnl { namespace hal { namespace serial {
RESULT try_run_loopback_test(HAL_SERIAL const *self);
}}}

/**
 * Initializes the serial port and configures it to use the specified baud rate.
 * @param self Serial port to initialize.
 * @param baud_rate Baud rate to use.
 */
namespace krnl { namespace hal { namespace serial {
void init(HAL_SERIAL *self, long baud_rate);
}}}

/**
 * Writes a byte to the serial port.
 * @param self Serial port to write to.
 * @param byte Byte to write.
 */
namespace krnl { namespace hal { namespace serial {
void write_byte(HAL_SERIAL *self, int byte);
}}}

/**
 * Reads a byte from the serial port.
 * @param self Serial port to read from.
 * @return Byte read from the serial port.
 */
namespace krnl { namespace hal { namespace serial {
int read_byte(HAL_SERIAL *self);
}}}

/* hal_trap *******************************************************************/

/** Stack frame when a trap occurs on the hardware. */
typedef struct hal_trap_frame HAL_TRAP_FRAME;

/** Displays a trap frame for diagnostics. */
namespace krnl { namespace hal { namespace trap {
void dump_frame(HAL_TRAP_FRAME const *frame);
}}}

/* hal_stacktrace **************************************************************/

/**
 * Displays a stack trace using the specified trap frame.
 * @param frame Trap frame to use when generating the stack trace.
 */
namespace krnl { namespace hal { namespace stacktrace {
void for_trap_frame(HAL_TRAP_FRAME const *frame);
}}}

/** Displays a stack trace using the current stack pointer. */
namespace krnl { namespace hal { namespace stacktrace {
void for_current(void);
}}}

/* hal_syscall ****************************************************************/

/** Trap number used for system calls. */
namespace krnl { namespace hal { namespace syscall {
extern uint32_t trap_number;
}}}

/**
 * Unpacks system call input from a HAL_TRAP_FRAME.
 * @param input_out Output structure that receives the unpacked system call input.
 * @param frame Trap frame to unpack.
 */
namespace krnl { namespace hal { namespace syscall {
void unpack_input(SYSCALL_INPUT *input_out, HAL_TRAP_FRAME const *frame);
}}}

/**
 * Prepares a system call return by writing the result to a HAL_TRAP_FRAME.
 * @param frame_out Trap frame to prepare.
 * @param result Result code to write.
 */
namespace krnl { namespace hal { namespace syscall {
void prepare_return(HAL_TRAP_FRAME *frame_out, uint32_t result);
}}}

/* hal_thread *****************************************************************/

/** Hardware-specific thread context. */
typedef struct hal_thread HAL_THREAD;

/**
 * Creates a new HAL_THREAD.
 * @param thread_out Output parameter that receives the new thread.
 *                   The value is undefined if the operation fails.
 * @param init_stack_base Base address of the initial stack, or NULL to use the kernel stack.
 * @param init_stack_size Size of the initial stack, or 0 to use the kernel stack.
 * @param entry Entry point of the thread.
 * @param data Value passed to `entry` when it is called.
 * @param is_user Whether the thread runs in user mode.
 * @return RESULT_OK on success; otherwise, an error code.
 */
namespace krnl { namespace hal { namespace thread {
RESULT create(HAL_THREAD **thread_out, uint32_t *init_stack_base, long init_stack_size, void (*entry)(void *), void *data, bool is_user);
}}}

/**
 * Deletes a HAL_THREAD.
 * @param self Thread to delete.
 */
namespace krnl { namespace hal { namespace thread {
void destroy(HAL_THREAD *self);
}}}

/**
 * Switches context from one HAL_THREAD to another.
 * @param from Thread to switch from.
 * @param to Thread to switch to.
 */
namespace krnl { namespace hal { namespace thread {
void switch_to(HAL_THREAD *from, HAL_THREAD *to);
}}}

/* Misc ***********************************************************************/

/** Disables interrupts. */
namespace krnl { namespace hal { namespace cpu {
void cli(void);
}}}
/** Enables interrupts. */
namespace krnl { namespace hal { namespace cpu {
void sti(void);
}}}
/** @return Whether interrupts are enabled. */
namespace krnl { namespace hal { namespace cpu {
bool is_irq_enabled(void);
}}}
/** Halts execution until an interrupt occurs. */
namespace krnl { namespace hal { namespace cpu {
void hlt(void);
}}}

/** Invalidates entire TLB. */
namespace krnl { namespace hal { namespace cpu {
void flush_tlb(void);
}}}

/** Enters critical section by disabling interrupts. Must be paired with leave_critical_section(). */
#define enter_critical_section()                        \
    bool crit_irq_saved_state__ = krnl::hal::cpu::is_irq_enabled(); \
    krnl::hal::cpu::cli();

/** Leaves critical section by restoring interrupts to previous state. Must be paired with enter_critical_section(). */
#define leave_critical_section()  \
    if (crit_irq_saved_state__) { \
        krnl::hal::cpu::sti();                \
    }

#endif

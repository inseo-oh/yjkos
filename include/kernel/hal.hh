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
namespace krnl {
namespace hal {
namespace console {
void write(int chr);
/**
 * Reads a character from the console.
 * @note This is a blocking call.
 * @return Character read from the console.
 */
int read(void);
}
} // namespace hal
} // namespace krnl

/* hal_io *********************************************************************/

/** I/O port address. */
typedef uint16_t HAL_PORT_ADDR;

/**
 * Writes an 8-bit value to a hardware I/O port.
 * @param port Address of the I/O port.
 * @param val Value to write.
 */
namespace krnl {
namespace hal {
namespace io {
void out8(HAL_PORT_ADDR port, uint8_t val);

/**
 * Writes a 16-bit value to a hardware I/O port.
 * @param port Address of the I/O port.
 * @param val Value to write.
 */
void out16(HAL_PORT_ADDR port, uint16_t val);

/**
 * Writes a 32-bit value to a hardware I/O port.
 * @param port Address of the I/O port.
 * @param val Value to write.
 */
void out32(HAL_PORT_ADDR port, uint32_t val);

/**
 * Reads an 8-bit value from a hardware I/O port.
 * @param port Address of the I/O port.
 * @return Value read from the I/O port.
 */
uint8_t in8(HAL_PORT_ADDR port);

/**
 * Reads a 16-bit value from a hardware I/O port.
 * @param port Address of the I/O port.
 * @return Value read from the I/O port.
 */
uint16_t in16(HAL_PORT_ADDR port);

/**
 * Reads a 32-bit value from a hardware I/O port.
 * @param port Address of the I/O port.
 * @return Value read from the I/O port.
 */
uint32_t in32(HAL_PORT_ADDR port);

/**
 * Reads a sequence of 16-bit values from an I/O port.
 * @param port Address of the I/O port.
 * @param buf Buffer to read values into. The buffer must hold `len` 16-bit values.
 * @param len Number of 16-bit values to read.
 */
void in16_rep(HAL_PORT_ADDR port, void *buf, size_t len);
}
} // namespace hal
} // namespace krnl

/* hal_mmu ********************************************************************/

/** Page size used by the hardware. */
namespace krnl {
namespace hal {
namespace mmu {
extern long page_size;

/**
 * @return Fixed address reserved for scratch mappings. The page can be mapped
 *         without allocating additional memory.
 */
void *scratch_map_base(void);
/** @return Start address of the kernel virtual memory allocation range. */
void *kernel_vm_start(void);
/** @return Exclusive end address of the kernel virtual memory allocation range. */
void *kernel_vm_end(void);
/** @return Base address of the kernel virtual address space. */
void *kernel_space_base(void);

/**
 * Checks whether a virtual address can be translated with the requested access.
 * This function does not trigger a hardware page fault.
 * @param ptr_out Output parameter that receives the physical address on success.
 *                The value is undefined if the operation fails.
 * @param virt_ptr Virtual address to translate.
 * @param flags Access flags to check, such as write or user access.
 * @return krnl::RESULT_OK on success; otherwise, an error code.
 */
krnl::RESULT emulate(krnl::PHYS_PTR *ptr_out, void *virt_ptr, krnl::VMM_MAP_FLAGS flags);

/**
 * Translates a virtual address to a physical address without checking access permissions.
 * @param ptr_out Output parameter that receives the physical address on success.
 *                The value is undefined if the operation fails.
 * @param virt_ptr Virtual address to translate.
 * @return krnl::RESULT_OK on success; otherwise, an error code.
 */
krnl::RESULT virtual_to_physical(krnl::PHYS_PTR *ptr_out, void *virt_ptr);

/**
 * Maps physical pages to a virtual address range.
 * @param virt_base Start of the virtual address range.
 * @param phys_base Start of the physical address range.
 * @param page_count Number of pages to map, starting at `virt_base` and `phys_base`.
 * @param flags Permission and option flags for the mapping.
 * @return krnl::RESULT_OK on success; otherwise, an error code.
 */
krnl::RESULT map(void *virt_base, krnl::PHYS_PTR phys_base, long page_count, krnl::VMM_MAP_FLAGS flags);

/**
 * Changes the permissions and options for a virtual address range.
 * @param virt_base Start of the virtual address range.
 * @param page_count Number of pages to update, starting at `virt_base`.
 * @param flags New permission and option flags for the mapping.
 * @return krnl::RESULT_OK on success; otherwise, an error code.
 */
krnl::RESULT remap(void *virt_base, long page_count, krnl::VMM_MAP_FLAGS flags);

/**
 * Unmaps a virtual address range.
 * @warning Ensure that no code is using any page in the range before unmapping it.
 * @param virt_base Start of the virtual address range.
 * @param page_count Number of pages to unmap, starting at `virt_base`.
 * @return krnl::RESULT_OK on success; otherwise, an error code.
 */
krnl::RESULT unmap(void *virt_base, long page_count);

/**
 * Maps a physical page at the address returned by krnl::hal::mmu::scratch_map_base().
 * @param phys_base Physical base address.
 */
void scratch_map(krnl::PHYS_PTR phys_base);
}
} // namespace hal
} // namespace krnl

/** Hardware-specific address space information. */
typedef struct hal_addrspace HAL_ADDRSPACE;

/**
 * Creates a new HAL_ADDRSPACE.
 * @param addrspace_out Output parameter that receives the new address space.
 *                      The value is undefined if the operation fails.
 * @param base Start address of the virtual memory region.
 * @param page_count Number of pages for the virtual memory region.
 * @param is_user Whether this address space describes user memory.
 * @return krnl::RESULT_OK on success; otherwise, an error code.
 */
namespace krnl {
namespace hal {
namespace mmu {
krnl::RESULT create_addrspace(HAL_ADDRSPACE **addrspace_out, void *base, long page_count, bool is_user);

/**
 * Deletes a HAL_ADDRSPACE.
 * @param self Address space to delete.
 */
void delete_addrspace(HAL_ADDRSPACE *self);

/**
 * Copies the current user-mode MMU page tables to a HAL_ADDRSPACE.
 * @param self Address space that receives the current page tables.
 */
void snapshot_current_to_addrspace(HAL_ADDRSPACE *self);
/**
 * Replaces the current user-mode MMU page tables with the contents of a HAL_ADDRSPACE.
 * @param self Address space that contains the page tables to load.
 */
void load_from_addrspace(HAL_ADDRSPACE const *self);
}
} // namespace hal
} // namespace krnl

/* krnl::hal::system::reboot *****************************************************************/

/** Reboots the computer. */
namespace krnl {
namespace hal {
namespace system {
void reboot(void);
}
} // namespace hal
} // namespace krnl

/* hal_serial *****************************************************************/

/** Hardware serial port configuration. */
typedef struct {
    long master_clock;       /**< Master clock of the serial port. */
    HAL_PORT_ADDR base_addr; /**< Base port address of the serial port. */
} HAL_SERIAL;

/**
 * Runs loopback test on the serial port.
 * @param self Serial port to test.
 * @return krnl::RESULT_OK on success; otherwise, an error code.
 */
namespace krnl {
namespace hal {
namespace serial {
krnl::RESULT try_run_loopback_test(HAL_SERIAL const *self);

/**
 * Initializes the serial port and configures it to use the specified baud rate.
 * @param self Serial port to initialize.
 * @param baud_rate Baud rate to use.
 */
void init(HAL_SERIAL *self, long baud_rate);

/**
 * Writes a byte to the serial port.
 * @param self Serial port to write to.
 * @param byte Byte to write.
 */
void write_byte(HAL_SERIAL *self, int byte);

/**
 * Reads a byte from the serial port.
 * @param self Serial port to read from.
 * @return Byte read from the serial port.
 */
int read_byte(HAL_SERIAL *self);
}
} // namespace hal
} // namespace krnl

/* hal_trap *******************************************************************/

/** Displays a trap frame for diagnostics. */
namespace krnl {
namespace hal {
namespace trap {
void dump_frame(krnl::HAL_TRAP_FRAME const *frame);
}
} // namespace hal
} // namespace krnl

/* hal_stacktrace **************************************************************/

/**
 * Displays a stack trace using the specified trap frame.
 * @param frame Trap frame to use when generating the stack trace.
 */
namespace krnl {
namespace hal {
namespace stacktrace {
void for_trap_frame(krnl::HAL_TRAP_FRAME const *frame);

/** Displays a stack trace using the current stack pointer. */
void for_current(void);
}
} // namespace hal
} // namespace krnl

/* hal_syscall ****************************************************************/

/** Trap number used for system calls. */
namespace krnl {
namespace hal {
namespace syscall {
extern uint32_t trap_number;

/**
 * Unpacks system call input from a krnl::HAL_TRAP_FRAME.
 * @param input_out Output structure that receives the unpacked system call input.
 * @param frame Trap frame to unpack.
 */
void unpack_input(krnl::SYSCALL_INPUT *input_out, krnl::HAL_TRAP_FRAME const *frame);

/**
 * Prepares a system call return by writing the result to a krnl::HAL_TRAP_FRAME.
 * @param frame_out Trap frame to prepare.
 * @param result Result code to write.
 */
void prepare_return(krnl::HAL_TRAP_FRAME *frame_out, uint32_t result);
}
} // namespace hal
} // namespace krnl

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
 * @return krnl::RESULT_OK on success; otherwise, an error code.
 */
namespace krnl {
namespace hal {
namespace thread {
krnl::RESULT create(HAL_THREAD **thread_out, uint32_t *init_stack_base, long init_stack_size, void (*entry)(void *), void *data, bool is_user);

/**
 * Deletes a HAL_THREAD.
 * @param self Thread to delete.
 */
void destroy(HAL_THREAD *self);

/**
 * Switches context from one HAL_THREAD to another.
 * @param from Thread to switch from.
 * @param to Thread to switch to.
 */
void switch_to(HAL_THREAD *from, HAL_THREAD *to);
}
} // namespace hal
} // namespace krnl

/* Misc ***********************************************************************/

/** Disables interrupts. */
namespace krnl {
namespace hal {
namespace cpu {
void cli(void);
/** Enables interrupts. */
void sti(void);
/** @return Whether interrupts are enabled. */
bool is_irq_enabled(void);
/** Halts execution until an interrupt occurs. */
void hlt(void);

/** Invalidates entire TLB. */
void flush_tlb(void);
}
} // namespace hal
} // namespace krnl

/** Enters critical section by disabling interrupts. Must be paired with leave_critical_section(). */
#define enter_critical_section()                                    \
    bool crit_irq_saved_state__ = krnl::hal::cpu::is_irq_enabled(); \
    krnl::hal::cpu::cli();

/** Leaves critical section by restoring interrupts to previous state. Must be paired with enter_critical_section(). */
#define leave_critical_section()  \
    if (crit_irq_saved_state__) { \
        krnl::hal::cpu::sti();    \
    }

#endif

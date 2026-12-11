/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef INCLUDE_USER_SYSCALL_HH__
#define INCLUDE_USER_SYSCALL_HH__
#include <kernel/mem/vmm.hh>
#include <kernel/syscall.hh>
#include <stddef.h>
#include <stdint.h>

namespace u {

namespace syscall {

/**
 * Writes up to four packed characters to the serial console.
 * @param packed_chars Characters packed into bytes, with the first character in the low byte.
 * @param count Number of characters to write. Values above four are treated as four.
 */
void console_write_chars(uint32_t packed_chars, uint32_t count);

/**
 * Reads the system time since boot in milliseconds.
 * The syscall currently returns only the low 32 bits of the kernel's 64-bit
 * tick count, so the value wraps after 2^32 milliseconds.
 * @return Milliseconds since boot, truncated to 32 bits.
 */
uint32_t ticktime_load(void);

/**
 * Returns and clears pending PIC IRQs selected by `irq_mask`.
 * @param irq_mask Bit N selects IRQ line N, for IRQ lines 0 through 15.
 * @return Bits set for selected IRQ lines that were pending.
 */
uint32_t pic_poll_irq(uint32_t irq_mask);

/**
 * Unmasks a PIC IRQ line.
 * @param irq_num IRQ line, from 0 through 15.
 * @return krnl::RESULT_OK on success; otherwise, an error code.
 */
krnl::RESULT pic_unmask_irq(uint32_t irq_num);

/**
 * Allocates a virtual memory object backed by physical memory.
 * Pages are mapped when first accessed.
 * @param ptr_out Output parameter that receives the object's base address.
 *                The value is undefined if the operation fails.
 * @param phys_base Page-aligned base address of the physical memory, or VMM_OBJECT_NO_PHYS
 *                  to allocate physical pages on demand.
 * @param size Requested size in bytes. It must be greater than zero.
 * @param flags Permissions and caching options for the mapping.
 * @return krnl::RESULT_OK on success; otherwise, an error code.
 */
krnl::RESULT vmm_alloc_object(void **ptr_out, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags);

/**
 * Allocates a virtual memory object at a specified address, backed by physical memory.
 * Pages are mapped when first accessed.
 * @param ptr_out Output parameter that receives the object's base address.
 *                The value is undefined if the operation fails.
 * @param virt_base Page-aligned base address for the object.
 * @param phys_base Page-aligned base address of the physical memory, or VMM_OBJECT_NO_PHYS
 *                  to allocate physical pages on demand.
 * @param size Requested size in bytes. It must be greater than zero.
 * @param flags Permissions and caching options for the mapping.
 * @return krnl::RESULT_OK on success; otherwise, an error code.
 */
krnl::RESULT vmm_alloc_object_at(void **ptr_out, void *virt_base, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags);

/**
 * Frees the virtual memory object whose base address is `ptr`.
 * @param ptr Base address of the object to free.
 */
void vmm_free(void *ptr);

/**
 * Allocates virtual memory at a specified address, with physical pages allocated on demand.
 * @param ptr_out Output parameter that receives the object's base address.
 *                The value is undefined if the operation fails.
 * @param virt_base Page-aligned base address for the object.
 * @param size Requested size in bytes. It must be greater than zero.
 * @param flags Permissions and caching options for the mapping.
 * @return krnl::RESULT_OK on success; otherwise, an error code.
 */
krnl::RESULT vmm_alloc_at(void **ptr_out, void *virt_base, long size, krnl::VMM_MAP_FLAGS flags);

/**
 * Allocates virtual memory, with physical pages allocated on demand.
 * @param ptr_out Output parameter that receives the object's base address.
 *                The value is undefined if the operation fails.
 * @param size Requested size in bytes. It must be greater than zero.
 * @param flags Permissions and caching options for the mapping.
 * @return krnl::RESULT_OK on success; otherwise, an error code.
 */
krnl::RESULT vmm_alloc(void **ptr_out, long size, krnl::VMM_MAP_FLAGS flags);

/**
 * Maps physical memory into the current user address space.
 * Pages are mapped when first accessed.
 * @param ptr_out Output parameter that receives the object's base address.
 *                The value is undefined if the operation fails.
 * @param phys_base Page-aligned base address of the physical memory.
 * @param size Requested size in bytes. It must be greater than zero.
 * @param flags Permissions and caching options for the mapping.
 * @return krnl::RESULT_OK on success; otherwise, an error code.
 */
krnl::RESULT vmm_map(void **ptr_out, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags);

/**
 * Maps physical memory at a specified address in the current user address space.
 * Pages are mapped when first accessed.
 * @param ptr_out Output parameter that receives the object's base address.
 *                The value is undefined if the operation fails.
 * @param virt_base Page-aligned base address for the mapping.
 * @param phys_base Page-aligned base address of the physical memory.
 * @param size Requested size in bytes. It must be greater than zero.
 * @param flags Permissions and caching options for the mapping.
 * @return krnl::RESULT_OK on success; otherwise, an error code.
 */
krnl::RESULT vmm_map_at(void **ptr_out, void *virt_base, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags);

/**
 * Maps a physical memory range that may start at an unaligned address.
 * @param ptr_out Output parameter that receives the page-aligned object's base address.
 *                The value is undefined if the operation fails.
 * @param phys_base Physical address of the range, which need not be page-aligned.
 * @param size Number of bytes to map. It must be greater than zero.
 * @param flags Permissions and caching options for the mapping.
 * @return Pointer corresponding to `phys_base`, or NULL if the mapping fails.
 */
void *vmm_map_unaligned(void **ptr_out, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags);

/**
 * Maps an unaligned physical memory range at a specified virtual address.
 * @param ptr_out Output parameter that receives the page-aligned object's base address.
 *                The value is undefined if the operation fails.
 * @param virt_base Page-aligned base address for the mapping.
 * @param phys_base Physical address of the range, which need not be page-aligned.
 * @param size Number of bytes to map. It must be greater than zero.
 * @param flags Permissions and caching options for the mapping.
 * @return Pointer corresponding to `phys_base`, or NULL if the mapping fails.
 */
void *vmm_map_unaligned_at(void **ptr_out, void *virt_base, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags);

/**
 * Writes an 8-bit value to an I/O port.
 * @param port Port number.
 * @param value Value to write.
 */
void io_out8(uint16_t port, uint8_t value);
/**
 * Writes a 16-bit value to an I/O port.
 * @param port Port number.
 * @param value Value to write.
 */
void io_out16(uint16_t port, uint16_t value);
/**
 * Writes a 32-bit value to an I/O port.
 * @param port Port number.
 * @param value Value to write.
 */
void io_out32(uint16_t port, uint32_t value);
/**
 * Reads an 8-bit value from an I/O port.
 * @param port Port number.
 * @return Value read from the port.
 */
uint8_t io_in8(uint16_t port);
/**
 * Reads a 16-bit value from an I/O port.
 * @param port Port number.
 * @return Value read from the port.
 */
uint16_t io_in16(uint16_t port);
/**
 * Reads a sequence of 16-bit values from an I/O port.
 * @param port Port number.
 * @param buf Buffer to receive the values. It must hold `len` 16-bit values.
 * @param len Number of 16-bit values to read.
 */
void io_in16_rep(uint16_t port, void *buf, size_t len);
/**
 * Reads a 32-bit value from an I/O port.
 * @param port Port number.
 * @return Value read from the port.
 */
uint32_t io_in32(uint16_t port);

} // namespace syscall

} // namespace u
#endif

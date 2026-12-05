/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

/** @file */
#ifndef YJKOS_H__
#define YJKOS_H__
#include <kernel/kernel.hh>
#include <kernel/mem.hh>
#include <stddef.h>
#include <stdint.h>

/** @return Userspace page size in bytes. */
uint64_t u_page_size(void);

/* kapi ************************************************************************/

/**
 * Reads the system time since boot in milliseconds.
 * The syscall currently returns only the low 32 bits of the kernel's 64-bit
 * tick count, so the value wraps after 2^32 milliseconds.
 * @return Milliseconds since boot, truncated to 32 bits.
 */
uint32_t u_ticktime_load(void);

/**
 * Allocates a virtual memory object backed by physical memory.
 * Pages are mapped when first accessed.
 * @param ptr_out Output parameter that receives the object's base address.
 *                The value is undefined if the operation fails.
 * @param phys_base Page-aligned base address of the physical memory, or VMM_OBJECT_NO_PHYS
 *                  to allocate physical pages on demand.
 * @param size Requested size in bytes. It must be greater than zero.
 * @param flags Permissions and caching options for the mapping.
 * @return RESULT_OK on success; otherwise, an error code.
 */
RESULT u_vmm_alloc_object(void **ptr_out, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);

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
 * @return RESULT_OK on success; otherwise, an error code.
 */
RESULT u_vmm_alloc_object_at(void **ptr_out, void *virt_base, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);

/**
 * Frees the virtual memory object whose base address is `ptr`.
 * @param ptr Base address of the object to free.
 */
void u_vmm_free(void *ptr);

/**
 * Allocates virtual memory at a specified address, with physical pages allocated on demand.
 * @param ptr_out Output parameter that receives the object's base address.
 *                The value is undefined if the operation fails.
 * @param virt_base Page-aligned base address for the object.
 * @param size Requested size in bytes. It must be greater than zero.
 * @param flags Permissions and caching options for the mapping.
 * @return RESULT_OK on success; otherwise, an error code.
 */
RESULT u_vmm_alloc_at(void **ptr_out, void *virt_base, long size, VMM_MAP_FLAGS flags);

/**
 * Allocates virtual memory, with physical pages allocated on demand.
 * @param ptr_out Output parameter that receives the object's base address.
 *                The value is undefined if the operation fails.
 * @param size Requested size in bytes. It must be greater than zero.
 * @param flags Permissions and caching options for the mapping.
 * @return RESULT_OK on success; otherwise, an error code.
 */
RESULT u_vmm_alloc(void **ptr_out, long size, VMM_MAP_FLAGS flags);

/**
 * Maps physical memory into the current user address space.
 * Pages are mapped when first accessed.
 * @param ptr_out Output parameter that receives the object's base address.
 *                The value is undefined if the operation fails.
 * @param phys_base Page-aligned base address of the physical memory.
 * @param size Requested size in bytes. It must be greater than zero.
 * @param flags Permissions and caching options for the mapping.
 * @return RESULT_OK on success; otherwise, an error code.
 */
RESULT u_vmm_map(void **ptr_out, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);

/**
 * Maps physical memory at a specified address in the current user address space.
 * Pages are mapped when first accessed.
 * @param ptr_out Output parameter that receives the object's base address.
 *                The value is undefined if the operation fails.
 * @param virt_base Page-aligned base address for the mapping.
 * @param phys_base Page-aligned base address of the physical memory.
 * @param size Requested size in bytes. It must be greater than zero.
 * @param flags Permissions and caching options for the mapping.
 * @return RESULT_OK on success; otherwise, an error code.
 */
RESULT u_vmm_map_at(void **ptr_out, void *virt_base, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);

/**
 * Maps a physical memory range that may start at an unaligned address.
 * @param ptr_out Output parameter that receives the page-aligned object's base address.
 *                The value is undefined if the operation fails.
 * @param phys_base Physical address of the range, which need not be page-aligned.
 * @param size Number of bytes to map. It must be greater than zero.
 * @param flags Permissions and caching options for the mapping.
 * @return Pointer corresponding to `phys_base`, or NULL if the mapping fails.
 */
void *u_vmm_map_unaligned(void **ptr_out, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);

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
void *u_vmm_map_unaligned_at(void **ptr_out, void *virt_base, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);

/**
 * Writes an 8-bit value to an I/O port.
 * @param port Port number.
 * @param value Value to write.
 */
void u_io_out8(uint16_t port, uint8_t value);
/**
 * Writes a 16-bit value to an I/O port.
 * @param port Port number.
 * @param value Value to write.
 */
void u_io_out16(uint16_t port, uint16_t value);
/**
 * Writes a 32-bit value to an I/O port.
 * @param port Port number.
 * @param value Value to write.
 */
void u_io_out32(uint16_t port, uint32_t value);
/**
 * Reads an 8-bit value from an I/O port.
 * @param port Port number.
 * @return Value read from the port.
 */
uint8_t u_io_in8(uint16_t port);
/**
 * Reads a 16-bit value from an I/O port.
 * @param port Port number.
 * @return Value read from the port.
 */
uint16_t u_io_in16(uint16_t port);
/**
 * Reads a 32-bit value from an I/O port.
 * @param port Port number.
 * @return Value read from the port.
 */
uint32_t u_io_in32(uint16_t port);

/* term ***********************************************************************/

/** Initializes the userspace text terminal. Repeated calls have no effect. */
void term_init(void);

/**
 * Writes a null-terminated string to the terminal.
 * @param str String to write.
 */
void term_write(char const *str);

/** Displays any buffered terminal output. */
void term_flush(void);

/* userspace allocation *******************************************************/

/** Tag passed to allocation expressions that return NULL on failure. */
struct NOTHROW_T {};
/** Nothrow allocation tag. */
extern NOTHROW_T const NOTHROW;

/**
 * Allocates memory without throwing.
 * @param size Number of bytes to allocate.
 * @param tag Nothrow allocation tag.
 * @return Pointer to the allocation, or NULL on failure.
 */
void *operator new(size_t size, NOTHROW_T const &tag) throw();
/**
 * Allocates an array without throwing.
 * @param size Number of bytes to allocate.
 * @param tag Nothrow allocation tag.
 * @return Pointer to the allocation, or NULL on failure.
 */
void *operator new[](size_t size, NOTHROW_T const &tag) throw();
/** Frees memory allocated by the nothrow allocation function. @param ptr Allocation to free. */
void operator delete(void *ptr) throw();
/** Frees memory allocated by the nothrow array allocation function. @param ptr Allocation to free. */
void operator delete[](void *ptr) throw();
/**
 * Frees memory when a nothrow-allocated object's constructor fails.
 * @param ptr Allocation to free.
 * @param tag Nothrow allocation tag.
 */
void operator delete(void *ptr, NOTHROW_T const &tag) throw();
/**
 * Frees memory when a nothrow-allocated array's constructor fails.
 * @param ptr Allocation to free.
 * @param tag Nothrow allocation tag.
 */
void operator delete[](void *ptr, NOTHROW_T const &tag) throw();

#endif

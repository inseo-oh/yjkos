/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

/** @file */
#ifndef YJKERNEL_KERNEL_KERNEL_H__
#define YJKERNEL_KERNEL_KERNEL_H__
#include <printf-4.2.1/printf.h>
#include <stdbool.h>
#include <stdint.h>

/* Types **********************************************************************/

/** Physical memory address. */
struct PHYS_PTR {
    uintptr_t addr; /**< Physical address in bytes. */

    PHYS_PTR(uintptr_t addr) : addr(addr) {}
};

/** Result of an operation. */
typedef enum {
    RESULT_OK = 0,                             /**< Operation completed successfully. */
    RESULT_ERR_TIMEOUT = 0xc000001,            /**< Operation timed out. */
    RESULT_ERR_IO = 0xc000002,                 /**< An input or output operation failed. */
    RESULT_ERR_NON_PRESENT_PAGE = 0xc000003,   /**< The requested memory page is not present. */
    RESULT_ERR_ACCESS_VIOLATION = 0xc000004,   /**< The requested access was denied. */
    RESULT_ERR_NOT_ENOUGH_MEMORY = 0xc000005,  /**< Insufficient memory is available. */
    RESULT_ERR_INVALID_EXECUTABLE = 0xc000006, /**< The executable image is invalid. */
    RESULT_ERR_ILLEGAL_POINTER = 0xc000007,    /**< The pointer value is invalid. */

    RESULT_ERR_DSH_INVALID_NAME_OR_ARGS = 0xcc00001, /**< The command name or its operands are not recognized. */
    RESULT_ERR_DSH_AMBIGUOUS_COMMAND = 0xcc00002     /**< The command name or an operand is ambiguous. */
} RESULT;

#ifdef YJKERNEL_SOURCE
/**
 * @param result Result value to describe.
 * @return Description of the specified result value.
 */
char const *kstrerror(RESULT result);
#endif

/** Opaque hardware trap frame type. */
typedef struct hal_trap_frame HAL_TRAP_FRAME;

/* ELF loader *****************************************************************/
/** Opaque virtual memory address space type. */
typedef struct vmm_addrspace VMM_ADDRSPACE;

#ifdef YJKERNEL_SOURCE
/**
 * Loads an ELF executable into an address space.
 * @param entrypoint_out Output parameter that receives the entry point on success.
 *                       The value is undefined if the operation fails.
 * @param program ELF image to load.
 * @param program_len Size of the ELF image in bytes.
 * @param addrspace Address space in which to load the image.
 * @return RESULT_OK on success; otherwise, an error code.
 */
RESULT elfloader(void **entrypoint_out, void const *program, long program_len, VMM_ADDRSPACE *addrspace);
#endif

/* Halt ***********************************************************************/
#ifdef YJKERNEL_SOURCE
/** Disables interrupts and halts the processor. Does not return. */
void hcf(void) __attribute__((noreturn));
#endif

/* Kernel entry point *********************************************************/

#ifdef YJKERNEL_SOURCE
/** Main entry point of the kernel. Does not return. */
void kmain(void) __attribute__((noreturn));
#endif

/* kmalloc ********************************************************************/

#ifdef YJKERNEL_SOURCE
/**
 * Allocates a block of kernel memory.
 * @param size Number of bytes to allocate.
 * @return Pointer to the allocated block, or NULL if allocation fails.
 */
void *kmalloc(long size);

/**
 * Frees a block of kernel memory.
 * @param ptr Pointer to the block to free.
 */
void kfree(void *ptr);

/**
 * Changes the size of an allocated block of kernel memory.
 * @note If the operation fails, the original block remains allocated and unchanged.
 *       If it succeeds, use the returned pointer to access the resized block.
 * @param ptr Pointer to the block to resize, or NULL to allocate a new block.
 * @param new_size New size of the block in bytes.
 * @return Pointer to the resized block, or NULL if the operation fails.
 */
void *krealloc(void *ptr, long new_size);

/**
 * Allocates memory for an array.
 * @note The allocated memory is not initialized to zero.
 * @param size Size of each element in bytes.
 * @param elements Number of elements to allocate.
 * @return Pointer to the allocated memory, or NULL if allocation fails.
 */
void *kcalloc(long size, long elements);

/**
 * Changes the size of an allocated array.
 * @note If the operation fails, the original block remains allocated and unchanged.
 *       If it succeeds, use the returned pointer to access the resized array.
 * @param ptr Pointer to the array to resize, or NULL to allocate a new array.
 * @param new_size Size of each element in bytes.
 * @param new_elems New number of elements.
 * @return Pointer to the resized array, or NULL if the operation fails.
 */
void *krealloc_array(void *ptr, long new_size, long new_elems);

/**
 * Expands the kernel heap using additional physical memory.
 * @return RESULT_OK on success; otherwise, an error code.
 */
RESULT kmalloc_expand_heap(void);

/** Displays kernel heap information. */
void kmalloc_show(void);
#endif

/* handle ********************************************************************/

/** String that identifies a handle's type. */
typedef char const *HANDLE_TYPE;
/** Integer identifier for an allocated handle. */
typedef int32_t HANDLE;

#ifdef YJKERNEL_SOURCE
/**
 * Allocates a handle for a data pointer.
 * @param handle_out Output parameter that receives the new handle.
 *                   The value is undefined if the operation fails.
 * @param type Type identifier associated with the handle.
 * @param data Pointer to the data associated with the handle.
 * @return RESULT_OK on success; otherwise, an error code.
 */
RESULT handles_alloc(HANDLE *handle_out, HANDLE_TYPE type, void *data);
/**
 * Frees a handle.
 * @param handle Handle to free. It must identify an allocated handle.
 */
void handles_free(HANDLE handle);
/**
 * Returns the type identifier associated with a handle.
 * @param handle Handle to query. It must identify an allocated handle.
 * @return Type identifier associated with the handle.
 */
HANDLE_TYPE handles_type_of(HANDLE handle);
/**
 * Returns the data pointer associated with a handle.
 * @param handle Handle to query. It must identify an allocated handle.
 * @return Data pointer associated with the handle.
 */
void *handles_get(HANDLE handle);
/** Displays information about allocated handles. */
void handles_show(void);
#endif

/* mem ************************************************************************/

/** Permissions and caching options for a virtual memory mapping. */
typedef enum {
    VMM_MAP_FLAG_NONE = 0,
    VMM_MAP_FLAG_WRITE = 1 << 0,        /**< Allow writes to the mapped pages. */
    VMM_MAP_FLAG_USER = 1 << 1,         /**< Allow access from user mode. */
    VMM_MAP_FLAG_CACHE_INHIBIT = 1 << 2 /**< Disable caching for the mapped pages. */
} VMM_MAP_FLAGS;

static inline VMM_MAP_FLAGS operator|(VMM_MAP_FLAGS a, VMM_MAP_FLAGS b) {
    return static_cast<VMM_MAP_FLAGS>(static_cast<unsigned int>(a) | static_cast<unsigned int>(b));
}
static inline VMM_MAP_FLAGS operator|=(VMM_MAP_FLAGS &a, VMM_MAP_FLAGS b) {
    return a = a | b;
}

/* panic ***********************************************************************/
#ifdef YJKERNEL_SOURCE
/**
 * Displays a panic message and halts the system. Does not return.
 * @param msg Message that describes the reason for the panic.
 */
void panic(char const *msg) __attribute__((noreturn));
#endif

/* pstring *********************************************************************/
#ifdef YJKERNEL_SOURCE
/**
 * Copies bytes from physical memory to a virtual memory buffer.
 * @param dest Destination buffer in virtual memory.
 * @param src Source address in physical memory.
 * @param len Number of bytes to copy.
 * @param cache_inhibit Whether to disable caching while accessing physical memory.
 */
void pmemcpy_in(void *dest, PHYS_PTR src, long len, bool cache_inhibit);
/**
 * Copies bytes from a virtual memory buffer to physical memory.
 * @param dest Destination address in physical memory.
 * @param src Source buffer in virtual memory.
 * @param len Number of bytes to copy.
 * @param cache_inhibit Whether to disable caching while accessing physical memory.
 */
void pmemcpy_out(PHYS_PTR dest, void const *src, long len, bool cache_inhibit);
/**
 * Fills a physical memory range with a byte value.
 * @param dest Start address of the physical memory range.
 * @param byte Byte value to write.
 * @param len Number of bytes to write.
 * @param cache_inhibit Whether to disable caching while accessing physical memory.
 */
void pmemset(PHYS_PTR dest, int byte, long len, bool cache_inhibit);
/**
 * Reads an 8-bit value from physical memory.
 * @param at Physical address to read.
 * @param cache_inhibit Whether to disable caching while accessing physical memory.
 * @return Value read from physical memory.
 */
uint8_t ppeek8(PHYS_PTR at, bool cache_inhibit);
/**
 * Reads a 16-bit value from physical memory.
 * @param at Physical address to read.
 * @param cache_inhibit Whether to disable caching while accessing physical memory.
 * @return Value read from physical memory.
 */
uint16_t ppeek16(PHYS_PTR at, bool cache_inhibit);
/**
 * Reads a 32-bit value from physical memory.
 * @param at Physical address to read.
 * @param cache_inhibit Whether to disable caching while accessing physical memory.
 * @return Value read from physical memory.
 */
uint32_t ppeek32(PHYS_PTR at, bool cache_inhibit);
/**
 * Writes an 8-bit value to physical memory.
 * @param to Physical address to write.
 * @param val Value to write.
 * @param cache_inhibit Whether to disable caching while accessing physical memory.
 */
void ppoke8(PHYS_PTR to, uint8_t val, bool cache_inhibit);
/**
 * Writes a 16-bit value to physical memory.
 * @param to Physical address to write.
 * @param val Value to write.
 * @param cache_inhibit Whether to disable caching while accessing physical memory.
 */
void ppoke16(PHYS_PTR to, uint16_t val, bool cache_inhibit);
/**
 * Writes a 32-bit value to physical memory.
 * @param to Physical address to write.
 * @param val Value to write.
 * @param cache_inhibit Whether to disable caching while accessing physical memory.
 */
void ppoke32(PHYS_PTR to, uint32_t val, bool cache_inhibit);
/**
 * Copies bytes between physical memory ranges.
 * @param dest Destination address in physical memory.
 * @param src Source address in physical memory.
 * @param len Number of bytes to copy.
 * @param cache_inhibit Whether to disable caching while accessing physical memory.
 */
void pmemcpy(PHYS_PTR dest, PHYS_PTR src, long len, bool cache_inhibit);
#endif

/* syscall ********************************************************************/

/** Maximum number of arguments in a system call. */
#define SYSCALL_MAX_PARAM_COUNT 4

/** System call that writes a character to the console. */
#define SYSCALL_WRITE_CHAR 0x00
/** System call that allocates a virtual memory object. */
#define SYSCALL_VMM_ALLOC_OBJECT 0x01
/** System call that allocates a virtual memory object at a specified address. */
#define SYSCALL_VMM_ALLOC_OBJECT_AT 0x02
/** System call that frees a virtual memory object. */
#define SYSCALL_VMM_FREE 0x03

/** Input values decoded from a system call trap frame. */
typedef struct {
    uint32_t func;                          /**< System call selector. */
    uint32_t args[SYSCALL_MAX_PARAM_COUNT]; /**< Arguments passed to the system call. */
} SYSCALL_INPUT;

#ifdef YJKERNEL_SOURCE
/** Registers the system call trap handler. */
void syscall_init(void);
#endif

/* ticktime *******************************************************************/
#ifdef YJKERNEL_SOURCE
/** Returns the system time in milliseconds. */
uint64_t ticktime_load(void);
/** Increments the system time by one millisecond. */
void ticktime_increment(void);
#endif

/* traps **********************************************************************/
/**
 * Callback invoked when a trap occurs.
 * @param trap_num Trap number that occurred.
 * @param frame Trap frame for the trap.
 */
typedef void(TRAP_CALLBACK)(int trap_num, HAL_TRAP_FRAME *frame);

#ifdef YJKERNEL_SOURCE
/**
 * Registers a callback for a trap number.
 * @param trap_num Trap number handled by the callback.
 * @param callback Function to call when the trap occurs.
 * @return RESULT_OK on success; otherwise, an error code.
 */
RESULT traps_register_handler(int trap_num, TRAP_CALLBACK callback);
/**
 * Calls the registered callbacks for a trap.
 * @param trap_num Trap number to dispatch.
 * @param frame Trap frame for the trap.
 */
extern "C" void traps_trap(int trap_num, HAL_TRAP_FRAME *frame);
/** Displays the registered trap handlers. */
void traps_show(void);
#endif

/* misc utilities *************************************************************/

/**
 * Checks whether adding `_x` and `_y` would exceed `_max_value`.
 * @note Arguments must be nonnegative values, and `_y` must not exceed `_max_value`.
 * @warning Arguments may be evaluated more than once. Do not use expressions with side effects.
 * @return Nonzero if the addition would overflow the specified maximum; otherwise, zero.
 */
#define add_will_overflow(_x, _y, _max_value) ((_max_value) - (_y) < (_x))
/**
 * Checks whether multiplying `_x` and `_y` would exceed `_max_value`.
 * @note Arguments must be nonnegative values. `_y` must be nonzero.
 * @warning Arguments may be evaluated more than once. Do not use expressions with side effects.
 * @return Nonzero if the multiplication would overflow the specified maximum; otherwise, zero.
 */
#define mul_will_overflow(_x, _y, _max_value) ((_max_value) / (_y) < (_x))

#endif

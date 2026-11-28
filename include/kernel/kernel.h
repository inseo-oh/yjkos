/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef YJKERNEL_KERNEL_KERNEL_H__
#define YJKERNEL_KERNEL_KERNEL_H__
#include <printf-4.2.1/printf.h>
#include <stdbool.h>
#include <stdint.h>

/* Types **********************************************************************/
typedef struct {
    uintptr_t addr;
} PHYS_PTR;

typedef enum {
    RESULT_OK = 0,
    RESULT_ERR_TIMEOUT = 0xc000001,
    RESULT_ERR_IO = 0xc000002,
    RESULT_ERR_NON_PRESENT_PAGE = 0xc000003,
    RESULT_ERR_ACCESS_VIOLATION = 0xc000004,
    RESULT_ERR_NOT_ENOUGH_MEMORY = 0xc000005,
    RESULT_ERR_INVALID_EXECUTABLE = 0xc000006,
    RESULT_ERR_ILLEGAL_POINTER = 0xc000007,

    RESULT_ERR_DSH_INVALID_NAME_OR_ARGS = 0xcc00001,
    RESULT_ERR_DSH_AMBIGUOUS_COMMAND = 0xcc00002,
} RESULT;

#ifdef YJKERNEL_SOURCE
char const *kstrerror(RESULT result);
#endif

typedef struct hal_trap_frame HAL_TRAP_FRAME;

/* elfloader() **********************************************************************/
typedef struct vmm_addrspace VMM_ADDRSPACE;

#ifdef YJKERNEL_SOURCE
RESULT elfloader(void **entrypoint_out, void const *program, long program_len, VMM_ADDRSPACE *addrspace);
#endif

/* hcf() **********************************************************************/
#ifdef YJKERNEL_SOURCE
void hcf(void) __attribute__((noreturn));
#endif

/* kmain() ********************************************************************/

#ifdef YJKERNEL_SOURCE
void kmain(void) __attribute__((noreturn));
#endif

/* kmalloc ********************************************************************/

#ifdef YJKERNEL_SOURCE
void *kmalloc(long size);
void kfree(void *ptr);
void *krealloc(void *ptr, long new_size);
void *kcalloc(long size, long elements);
void *krealloc_array(void *ptr, long new_size, long new_elems);
RESULT kmalloc_expand_heap(void);
void kmalloc_show(void);
#endif

/* handle ********************************************************************/

/* Handle type is a string, but pointer itself is used as key */
typedef char const *HANDLE_TYPE;
typedef int32_t HANDLE;

#ifdef YJKERNEL_SOURCE
RESULT handles_alloc(HANDLE *handle_out, HANDLE_TYPE type, void *data);
void handles_free(HANDLE handle);
HANDLE_TYPE handles_type_of(HANDLE handle);
void *handles_get(HANDLE handle);
void handles_show(void);
#endif

/* mem ************************************************************************/

typedef enum {
    VMM_MAP_FLAG_WRITE = 1 << 0,
    VMM_MAP_FLAG_USER = 1 << 1,
    VMM_MAP_FLAG_CACHE_INHIBIT = 1 << 2
} VMM_MAP_FLAGS;

/* panic ***********************************************************************/
#ifdef YJKERNEL_SOURCE
void panic(char const *msg) __attribute__((noreturn));
#endif

/* pstring *********************************************************************/
#ifdef YJKERNEL_SOURCE
void pmemcpy_in(void *dest, PHYS_PTR src, long len, bool cache_inhibit);
void pmemcpy_out(PHYS_PTR dest, void const *src, long len, bool cache_inhibit);
void pmemset(PHYS_PTR dest, int byte, long len, bool cache_inhibit);
uint8_t ppeek8(PHYS_PTR at, bool cache_inhibit);
uint16_t ppeek16(PHYS_PTR at, bool cache_inhibit);
uint32_t ppeek32(PHYS_PTR at, bool cache_inhibit);
void ppoke8(PHYS_PTR to, uint8_t val, bool cache_inhibit);
void ppoke16(PHYS_PTR to, uint16_t val, bool cache_inhibit);
void ppoke32(PHYS_PTR to, uint32_t val, bool cache_inhibit);
void pmemcpy(PHYS_PTR dest, PHYS_PTR src, long len, bool cache_inhibit);
#endif

/* syscall ********************************************************************/

#define SYSCALL_MAX_PARAM_COUNT 4

#define SYSCALL_WRITE_CHAR 0x00
#define SYSCALL_VMM_ALLOC_OBJECT 0x01
#define SYSCALL_VMM_ALLOC_OBJECT_AT 0x02
#define SYSCALL_VMM_FREE 0x03

typedef struct {
    uint32_t func;
    uint32_t args[SYSCALL_MAX_PARAM_COUNT];
} SYSCALL_INPUT;

#ifdef YJKERNEL_SOURCE
void syscall_init(void);
#endif

/* ticktime *******************************************************************/
#ifdef YJKERNEL_SOURCE
uint64_t ticktime_load(void);
void ticktime_increment(void);
#endif

/* traps **********************************************************************/
typedef void(TRAP_CALLBACK)(int trap_num, HAL_TRAP_FRAME *frame);

#ifdef YJKERNEL_SOURCE
RESULT traps_register_handler(int trap_num, TRAP_CALLBACK callback);
void traps_trap(int trap_num, HAL_TRAP_FRAME *frame);
void traps_show(void);
#endif

/* misc utilities *************************************************************/

#define add_will_overflow(_x, _y, _max_value) ((_max_value) - (_y) < (_x))
#define mul_will_overflow(_x, _y, _max_value) ((_max_value) / (_y) < (_x))

#endif

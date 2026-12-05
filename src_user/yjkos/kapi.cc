/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <kernel/kernel.hh>
#include <kernel/mem.hh>
#include <stddef.h>
#include <stdint.h>
#include <user/yjkos.hh>

#define SYSCALL_TRAP_NUMBER 0xa1

static uint32_t syscall4(uint32_t syscall_num, uint32_t arg1, uint32_t arg2, uint32_t arg3, uint32_t arg4) {
    __asm__ volatile(
        "int %5"
        : "+a"(syscall_num)
        : "b"(arg1),
          "c"(arg2),
          "d"(arg3),
          "D"(arg4),
          "i"(SYSCALL_TRAP_NUMBER)
        : "memory");

    return syscall_num;
}
static uint32_t syscall3(uint32_t syscall_num, uint32_t arg1, uint32_t arg2, uint32_t arg3) {
    return syscall4(syscall_num, arg1, arg2, arg3, 0);
}
static uint32_t syscall2(uint32_t syscall_num, uint32_t arg1, uint32_t arg2) {
    return syscall3(syscall_num, arg1, arg2, 0);
}
static uint32_t syscall1(uint32_t syscall_num, uint32_t arg1) {
    return syscall2(syscall_num, arg1, 0);
}
static uint32_t syscall0(uint32_t syscall_num) {
    return syscall1(syscall_num, 0);
}

uint64_t u_page_size(void) {
    /* TODO: Get this from kernel */
    return 4096;
}

uint32_t u_ticktime_load(void) {
    return syscall0(SYSCALL_GET_TICKTIME);
}

/*******************************************************************************
 * Printing
 ******************************************************************************/

/* for tb_printf */
void _putchar(char ch) {
    syscall1(SYSCALL_WRITE_CHAR, ch);

    /* Ad-hoc */
    char str[2] = {ch, 0};
    term_write(str);
}

/*******************************************************************************
 * VM control
 ******************************************************************************/

RESULT u_vmm_alloc_object(void **ptr_out, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags) {
    uint32_t result = syscall3(SYSCALL_VMM_ALLOC_OBJECT, phys_base.addr, size, flags);
    if (0xc0000000 <= result) {
        return static_cast<RESULT>(result);
    }
    *ptr_out = (void *)(uintptr_t)result;
    return RESULT_OK;
}
RESULT u_vmm_alloc_object_at(void **ptr_out, void *virt_base, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags) {
    uint32_t result = syscall4(SYSCALL_VMM_ALLOC_OBJECT_AT, (uintptr_t)virt_base, phys_base.addr, size, flags);
    if (0xc0000000 <= result) {
        return static_cast<RESULT>(result);
    }
    *ptr_out = (void *)(uintptr_t)result;
    return RESULT_OK;
}
void u_vmm_free(void *ptr) {
    syscall1(SYSCALL_VMM_FREE, (uintptr_t)ptr);
}
RESULT u_vmm_alloc_at(void **ptr_out, void *virt_base, long size, VMM_MAP_FLAGS flags) {
    return u_vmm_alloc_object_at(ptr_out, virt_base, VMM_OBJECT_NO_PHYS, size, flags);
}
RESULT u_vmm_alloc(void **ptr_out, long size, VMM_MAP_FLAGS flags) {
    return u_vmm_alloc_object(ptr_out, VMM_OBJECT_NO_PHYS, size, flags);
}
RESULT u_vmm_map(void **ptr_out, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags) {
    return u_vmm_alloc_object(ptr_out, phys_base, size, flags);
}
RESULT u_vmm_map_at(void **ptr_out, void *virt_base, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags) {
    return u_vmm_alloc_object_at(ptr_out, virt_base, phys_base, size, flags);
}
void *u_vmm_map_unaligned(void **ptr_out, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags) {
    uintptr_t offset = (uintptr_t)phys_base.addr % u_page_size();
    PHYS_PTR page_base = phys_base.addr - offset;
    long actual_size = size + offset;

    RESULT res = u_vmm_map(ptr_out, page_base, actual_size, flags);
    if (res != RESULT_OK) {
        return NULL;
    }
    return (void *)((uintptr_t)(*ptr_out) + offset);
}
void *u_vmm_map_unaligned_at(void **ptr_out, void *virt_base, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags) {
    uintptr_t offset = (uintptr_t)phys_base.addr % u_page_size();
    PHYS_PTR page_base = phys_base.addr - offset;
    long actual_size = size + offset;

    RESULT res = u_vmm_map_at(ptr_out, virt_base, page_base, actual_size, flags);
    if (res != RESULT_OK) {
        return NULL;
    }
    return (void *)((uintptr_t)(*ptr_out) + offset);
}

/*******************************************************************************
 * I/O ports
 ******************************************************************************/

void u_io_out8(uint16_t port, uint8_t value) {
    syscall2(SYSCALL_IO_OUT8, port, value);
}
void u_io_out16(uint16_t port, uint16_t value) {
    syscall2(SYSCALL_IO_OUT16, port, value);
}
void u_io_out32(uint16_t port, uint32_t value) {
    syscall2(SYSCALL_IO_OUT32, port, value);
}
uint8_t u_io_in8(uint16_t port) {
    return (uint8_t)syscall1(SYSCALL_IO_IN8, port);
}
uint16_t u_io_in16(uint16_t port) {
    return (uint16_t)syscall1(SYSCALL_IO_IN16, port);
}
uint32_t u_io_in32(uint16_t port) {
    return syscall1(SYSCALL_IO_IN32, port);
}

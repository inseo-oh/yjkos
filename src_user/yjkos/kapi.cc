/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <kernel/mem/vmm.hh>
#include <kernel/phys.hh>
#include <kernel/result.hh>
#include <kernel/syscall.hh>
#include <stddef.h>
#include <stdint.h>
#include <user/syscall.hh>
#include <user/system.hh>
#include <user/term.hh>

enum { SYSCALL_TRAP_NUMBER = 0xa1 };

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

uint32_t u::syscall::ticktime_load(void) {
    return syscall0(krnl::syscall::GET_TICKTIME);
}
uint32_t u::syscall::pic_poll_irq(uint32_t irq_mask) {
    return syscall1(krnl::syscall::PIC_POLL_IRQ, irq_mask);
}
krnl::RESULT u::syscall::pic_unmask_irq(uint32_t irq_num) {
    return static_cast<krnl::RESULT>(syscall1(krnl::syscall::PIC_UNMASK_IRQ, irq_num));
}

/*******************************************************************************
 * Printing
 ******************************************************************************/

/* for tb_printf */
void _putchar(char ch) {
    syscall1(krnl::syscall::WRITE_CHAR, ch);

    /* Ad-hoc */
    char str[2] = {ch, 0};
    u::term::write(str);
}

/*******************************************************************************
 * VM control
 ******************************************************************************/

krnl::RESULT u::syscall::vmm_alloc_object(void **ptr_out, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags) {
    uint32_t result = syscall3(krnl::syscall::VMM_ALLOC_OBJECT, phys_base.addr, size, flags);
    if (result < 0x80000000 || 0xc0000000 <= result) {
        return static_cast<krnl::RESULT>(result);
    }
    *ptr_out = (void *)(uintptr_t)result;
    return krnl::RESULT_OK;
}
krnl::RESULT u::syscall::vmm_alloc_object_at(void **ptr_out, void *virt_base, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags) {
    uint32_t result = syscall4(krnl::syscall::VMM_ALLOC_OBJECT_AT, (uintptr_t)virt_base, phys_base.addr, size, flags);
    if (result < 0x80000000 || 0xc0000000 <= result) {
        return static_cast<krnl::RESULT>(result);
    }
    *ptr_out = (void *)(uintptr_t)result;
    return krnl::RESULT_OK;
}
void u::syscall::vmm_free(void *ptr) {
    syscall1(krnl::syscall::VMM_FREE, (uintptr_t)ptr);
}
krnl::RESULT u::syscall::vmm_alloc_at(void **ptr_out, void *virt_base, long size, krnl::VMM_MAP_FLAGS flags) {
    return u::syscall::vmm_alloc_object_at(ptr_out, virt_base, krnl::VMM_OBJECT_NO_PHYS, size, flags);
}
krnl::RESULT u::syscall::vmm_alloc(void **ptr_out, long size, krnl::VMM_MAP_FLAGS flags) {
    return u::syscall::vmm_alloc_object(ptr_out, krnl::VMM_OBJECT_NO_PHYS, size, flags);
}
krnl::RESULT u::syscall::vmm_map(void **ptr_out, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags) {
    return u::syscall::vmm_alloc_object(ptr_out, phys_base, size, flags);
}
krnl::RESULT u::syscall::vmm_map_at(void **ptr_out, void *virt_base, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags) {
    return u::syscall::vmm_alloc_object_at(ptr_out, virt_base, phys_base, size, flags);
}
void *u::syscall::vmm_map_unaligned(void **ptr_out, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags) {
    uintptr_t offset = (uintptr_t)phys_base.addr % u::system::page_size();
    krnl::PHYS_PTR page_base = phys_base.addr - offset;
    long actual_size = size + offset;

    krnl::RESULT res = u::syscall::vmm_map(ptr_out, page_base, actual_size, flags);
    if (res != krnl::RESULT_OK) {
        return NULL;
    }
    return (void *)((uintptr_t)(*ptr_out) + offset);
}
void *u::syscall::vmm_map_unaligned_at(void **ptr_out, void *virt_base, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags) {
    uintptr_t offset = (uintptr_t)phys_base.addr % u::system::page_size();
    krnl::PHYS_PTR page_base = phys_base.addr - offset;
    long actual_size = size + offset;

    krnl::RESULT res = u::syscall::vmm_map_at(ptr_out, virt_base, page_base, actual_size, flags);
    if (res != krnl::RESULT_OK) {
        return NULL;
    }
    return (void *)((uintptr_t)(*ptr_out) + offset);
}

/*******************************************************************************
 * I/O ports
 ******************************************************************************/

void u::syscall::io_out8(uint16_t port, uint8_t value) {
    syscall2(krnl::syscall::IO_OUT8, port, value);
}
void u::syscall::io_out16(uint16_t port, uint16_t value) {
    syscall2(krnl::syscall::IO_OUT16, port, value);
}
void u::syscall::io_out32(uint16_t port, uint32_t value) {
    syscall2(krnl::syscall::IO_OUT32, port, value);
}
uint8_t u::syscall::io_in8(uint16_t port) {
    return (uint8_t)syscall1(krnl::syscall::IO_IN8, port);
}
uint16_t u::syscall::io_in16(uint16_t port) {
    return (uint16_t)syscall1(krnl::syscall::IO_IN16, port);
}
void u::syscall::io_in16_rep(uint16_t port, void *buf, size_t len) {
    syscall3(krnl::syscall::IO_IN16_REP, port, (uintptr_t)buf, len);
}
uint32_t u::syscall::io_in32(uint16_t port) {
    return syscall1(krnl::syscall::IO_IN32, port);
}

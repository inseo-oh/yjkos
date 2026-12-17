// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include <kernel/mem/vmm.hh>
#include <kernel/phys.hh>
#include <kernel/result.hh>
#include <kernel/syscall.hh>
#include <stddef.h>
#include <stdint.h>
#include <user/syscall.hh>
#include <user/system.hh>

enum { SYSCALL_TRAP_NUM = 0xa1 };

static uint32_t syscall4(uint32_t syscall_num, uint32_t arg1, uint32_t arg2, uint32_t arg3, uint32_t arg4) {
    __asm__ volatile(
        "int %5"
        : "+a"(syscall_num)
        : "b"(arg1),
          "c"(arg2),
          "d"(arg3),
          "D"(arg4),
          "i"(SYSCALL_TRAP_NUM)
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

uint32_t u::syscall::get_uptime_ms(void) {
    return syscall0(krnl::syscall::GET_UPTIME_MS);
}
krnl::RESULT u::syscall::load_program(void const *program, size_t program_len) {
    return static_cast<krnl::RESULT>(syscall2(krnl::syscall::LOAD_PROGRAM, (uintptr_t)program, program_len));
}
uint32_t u::syscall::pic_poll_irq(uint32_t irq_mask) {
    return syscall1(krnl::syscall::PIC_POLL_IRQ, irq_mask);
}
krnl::RESULT u::syscall::pic_unmask_irq(uint32_t irq_num) {
    return static_cast<krnl::RESULT>(syscall1(krnl::syscall::PIC_UNMASK_IRQ, irq_num));
}

//==============================================================================
// Printing
// =============================================================================

void u::syscall::console_write_chars(uint32_t packed_chars, uint32_t count) {
    syscall2(krnl::syscall::WRITE_CHARS, packed_chars, count);
}

//==============================================================================
// VM control
//==============================================================================

krnl::RESULT u::syscall::vmm_alloc_obj(void **obj_base_out, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags) {
    uint32_t result = syscall3(krnl::syscall::VMM_ALLOC_OBJ, phys_base.phys_addr, size, flags);
    if (result < 0x80000000 || 0xc0000000 <= result) {
        return static_cast<krnl::RESULT>(result);
    }
    *obj_base_out = (void *)(uintptr_t)result;
    return krnl::RESULT_OK;
}
krnl::RESULT u::syscall::vmm_alloc_obj_at(void **obj_base_out, void *virt_base, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags) {
    uint32_t result = syscall4(krnl::syscall::VMM_ALLOC_OBJ_AT, (uintptr_t)virt_base, phys_base.phys_addr, size, flags);
    if (result < 0x80000000 || 0xc0000000 <= result) {
        return static_cast<krnl::RESULT>(result);
    }
    *obj_base_out = (void *)(uintptr_t)result;
    return krnl::RESULT_OK;
}
void u::syscall::vmm_free(void *obj_base) {
    syscall1(krnl::syscall::VMM_FREE, (uintptr_t)obj_base);
}
krnl::RESULT u::syscall::vmm_alloc_at(void **obj_base_out, void *virt_base, long size, krnl::VMM_MAP_FLAGS flags) {
    return u::syscall::vmm_alloc_obj_at(obj_base_out, virt_base, krnl::vmm::OBJ_NO_PHYS, size, flags);
}
krnl::RESULT u::syscall::vmm_alloc(void **obj_base_out, long size, krnl::VMM_MAP_FLAGS flags) {
    return u::syscall::vmm_alloc_obj(obj_base_out, krnl::vmm::OBJ_NO_PHYS, size, flags);
}
krnl::RESULT u::syscall::vmm_map(void **obj_base_out, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags) {
    return u::syscall::vmm_alloc_obj(obj_base_out, phys_base, size, flags);
}
krnl::RESULT u::syscall::vmm_map_at(void **obj_base_out, void *virt_base, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags) {
    return u::syscall::vmm_alloc_obj_at(obj_base_out, virt_base, phys_base, size, flags);
}
void *u::syscall::vmm_map_unaligned(void **obj_base_out, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags) {
    uintptr_t offset = (uintptr_t)phys_base.phys_addr % u::system::page_size();
    krnl::PHYS_PTR page_base = phys_base.phys_addr - offset;
    long actual_size = size + offset;

    krnl::RESULT res = u::syscall::vmm_map(obj_base_out, page_base, actual_size, flags);
    if (res != krnl::RESULT_OK) {
        return NULL;
    }
    return (void *)((uintptr_t)(*obj_base_out) + offset);
}
void *u::syscall::vmm_map_unaligned_at(void **obj_base_out, void *virt_base, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags) {
    uintptr_t offset = (uintptr_t)phys_base.phys_addr % u::system::page_size();
    krnl::PHYS_PTR page_base = phys_base.phys_addr - offset;
    long actual_size = size + offset;

    krnl::RESULT res = u::syscall::vmm_map_at(obj_base_out, virt_base, page_base, actual_size, flags);
    if (res != krnl::RESULT_OK) {
        return NULL;
    }
    return (void *)((uintptr_t)(*obj_base_out) + offset);
}

//==============================================================================
// I/O ports
//==============================================================================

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

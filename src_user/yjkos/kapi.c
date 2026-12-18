// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include <kernel/mem/vmm.h>
#include <kernel/phys.h>
#include <kernel/result.h>
#include <kernel/syscall.h>
#include <stddef.h>
#include <stdint.h>
#include <user/syscall.h>
#include <user/system.h>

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

uint32_t syscall_get_uptime_ms(void) {
    return syscall0(SYSCALL_GET_UPTIME_MS);
}
RESULT syscall_load_program(void const *program, size_t program_len) {
    return (RESULT)(syscall2(SYSCALL_LOAD_PROGRAM, (uintptr_t)program, program_len));
}
uint32_t syscall_pic_poll_irq(uint32_t irq_mask) {
    return syscall1(SYSCALL_PIC_POLL_IRQ, irq_mask);
}
RESULT syscall_pic_unmask_irq(uint32_t irq_num) {
    return (RESULT)(syscall1(SYSCALL_PIC_UNMASK_IRQ, irq_num));
}

//==============================================================================
// Printing
// =============================================================================

void syscall_console_write_chars(uint32_t packed_chars, uint32_t count) {
    syscall2(SYSCALL_WRITE_CHARS, packed_chars, count);
}

//==============================================================================
// VM control
//==============================================================================

RESULT syscall_vmm_alloc_obj(void **obj_base_out, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags) {
    uint32_t result = syscall3(SYSCALL_VMM_ALLOC_OBJ, phys_base.phys_addr, size, flags);
    if (result < 0x80000000 || 0xc0000000 <= result) {
        return (RESULT)(result);
    }
    *obj_base_out = (void *)(uintptr_t)result;
    return RESULT_OK;
}
RESULT syscall_vmm_alloc_obj_at(void **obj_base_out, void *virt_base, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags) {
    uint32_t result = syscall4(SYSCALL_VMM_ALLOC_OBJ_AT, (uintptr_t)virt_base, phys_base.phys_addr, size, flags);
    if (result < 0x80000000 || 0xc0000000 <= result) {
        return (RESULT)(result);
    }
    *obj_base_out = (void *)(uintptr_t)result;
    return RESULT_OK;
}
void syscall_vmm_free(void *obj_base) {
    syscall1(SYSCALL_VMM_FREE, (uintptr_t)obj_base);
}
RESULT syscall_vmm_alloc_at(void **obj_base_out, void *virt_base, long size, VMM_MAP_FLAGS flags) {
    return syscall_vmm_alloc_obj_at(obj_base_out, virt_base, VMM_OBJ_NO_PHYS, size, flags);
}
RESULT syscall_vmm_alloc(void **obj_base_out, long size, VMM_MAP_FLAGS flags) {
    return syscall_vmm_alloc_obj(obj_base_out, VMM_OBJ_NO_PHYS, size, flags);
}
RESULT syscall_vmm_map(void **obj_base_out, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags) {
    return syscall_vmm_alloc_obj(obj_base_out, phys_base, size, flags);
}
RESULT syscall_vmm_map_at(void **obj_base_out, void *virt_base, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags) {
    return syscall_vmm_alloc_obj_at(obj_base_out, virt_base, phys_base, size, flags);
}
void *syscall_vmm_map_unaligned(void **obj_base_out, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags) {
    uintptr_t offset = (uintptr_t)phys_base.phys_addr % system_page_size();
    PHYS_PTR page_base = (PHYS_PTR){.phys_addr = phys_base.phys_addr - offset};
    long actual_size = size + offset;

    RESULT res = syscall_vmm_map(obj_base_out, page_base, actual_size, flags);
    if (res != RESULT_OK) {
        return NULL;
    }
    return (void *)((uintptr_t)(*obj_base_out) + offset);
}
void *syscall_vmm_map_unaligned_at(void **obj_base_out, void *virt_base, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags) {
    uintptr_t offset = (uintptr_t)phys_base.phys_addr % system_page_size();
    PHYS_PTR page_base = (PHYS_PTR){.phys_addr = phys_base.phys_addr - offset};
    long actual_size = size + offset;

    RESULT res = syscall_vmm_map_at(obj_base_out, virt_base, page_base, actual_size, flags);
    if (res != RESULT_OK) {
        return NULL;
    }
    return (void *)((uintptr_t)(*obj_base_out) + offset);
}

//==============================================================================
// I/O ports
//==============================================================================

void syscall_io_out8(uint16_t port, uint8_t value) {
    syscall2(SYSCALL_IO_OUT8, port, value);
}
void syscall_io_out16(uint16_t port, uint16_t value) {
    syscall2(SYSCALL_IO_OUT16, port, value);
}
void syscall_io_out32(uint16_t port, uint32_t value) {
    syscall2(SYSCALL_IO_OUT32, port, value);
}
uint8_t syscall_io_in8(uint16_t port) {
    return (uint8_t)syscall1(SYSCALL_IO_IN8, port);
}
uint16_t syscall_io_in16(uint16_t port) {
    return (uint16_t)syscall1(SYSCALL_IO_IN16, port);
}
void syscall_io_in16_rep(uint16_t port, void *buf, size_t len) {
    syscall3(SYSCALL_IO_IN16_REP, port, (uintptr_t)buf, len);
}
uint32_t syscall_io_in32(uint16_t port) {
    return syscall1(SYSCALL_IO_IN32, port);
}

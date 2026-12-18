// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once
#include <kernel/mem/vmm.h>
#include <kernel/syscall.h>
#include <stddef.h>
#include <stdint.h>

void syscall_console_write_chars(uint32_t packed_chars, uint32_t count);
uint32_t syscall_get_uptime_ms(void);
RESULT syscall_load_program(void const *program, size_t program_len);
uint32_t syscall_pic_poll_irq(uint32_t irq_mask);
RESULT syscall_pic_unmask_irq(uint32_t irq_num);
RESULT syscall_vmm_alloc_obj(void **obj_base_out, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);
RESULT syscall_vmm_alloc_obj_at(void **obj_base_out, void *virt_base, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);
void syscall_vmm_free(void *obj_base);
RESULT syscall_vmm_alloc_at(void **obj_base_out, void *virt_base, long size, VMM_MAP_FLAGS flags);
RESULT syscall_vmm_alloc(void **obj_base_out, long size, VMM_MAP_FLAGS flags);
RESULT syscall_vmm_map(void **obj_base_out, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);
RESULT syscall_vmm_map_at(void **obj_base_out, void *virt_base, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);
void *syscall_vmm_map_unaligned(void **obj_base_out, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);
void *syscall_vmm_map_unaligned_at(void **obj_base_out, void *virt_base, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);

void syscall_io_out8(uint16_t port, uint8_t value);
void syscall_io_out16(uint16_t port, uint16_t value);
void syscall_io_out32(uint16_t port, uint32_t value);
uint8_t syscall_io_in8(uint16_t port);
uint16_t syscall_io_in16(uint16_t port);
void syscall_io_in16_rep(uint16_t port, void *buf, size_t len);
uint32_t syscall_io_in32(uint16_t port);

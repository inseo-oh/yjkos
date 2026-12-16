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

void console_write_chars(uint32_t packed_chars, uint32_t count);

uint32_t get_uptime_ms(void);

uint32_t pic_poll_irq(uint32_t irq_mask);

krnl::RESULT pic_unmask_irq(uint32_t irq_num);

krnl::RESULT vmm_alloc_obj(void **obj_base_out, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags);

krnl::RESULT vmm_alloc_obj_at(void **obj_base_out, void *virt_base, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags);

void vmm_free(void *obj_base);

krnl::RESULT vmm_alloc_at(void **obj_base_out, void *virt_base, long size, krnl::VMM_MAP_FLAGS flags);

krnl::RESULT vmm_alloc(void **obj_base_out, long size, krnl::VMM_MAP_FLAGS flags);

krnl::RESULT vmm_map(void **obj_base_out, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags);

krnl::RESULT vmm_map_at(void **obj_base_out, void *virt_base, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags);

void *vmm_map_unaligned(void **obj_base_out, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags);

void *vmm_map_unaligned_at(void **obj_base_out, void *virt_base, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags);

void io_out8(uint16_t port, uint8_t value);
void io_out16(uint16_t port, uint16_t value);
void io_out32(uint16_t port, uint32_t value);
uint8_t io_in8(uint16_t port);
uint16_t io_in16(uint16_t port);
void io_in16_rep(uint16_t port, void *buf, size_t len);
uint32_t io_in32(uint16_t port);

} // namespace syscall

} // namespace u
#endif

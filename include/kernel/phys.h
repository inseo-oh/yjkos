// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once
#include <stdint.h>

typedef struct PHYS_PTR {
    uintptr_t phys_addr;
} PHYS_PTR;

#ifdef YJKERNEL_SOURCE
void phys_ptr_copy_to(PHYS_PTR self, void *dest, long len);
void phys_ptr_copy_from(PHYS_PTR self, void const *src, long len);
void phys_ptr_copy_from_phys(PHYS_PTR self, PHYS_PTR src, long len);
void phys_ptr_set(PHYS_PTR self, int byte, long len);
uint8_t phys_ptr_read8(PHYS_PTR self);
uint16_t phys_ptr_read16(PHYS_PTR self);
uint32_t phys_ptr_read32(PHYS_PTR self);
void phys_ptr_write8(PHYS_PTR self, uint8_t val);
void phys_ptr_write16(PHYS_PTR self, uint16_t val);
void phys_ptr_write32(PHYS_PTR self, uint32_t val);
#endif

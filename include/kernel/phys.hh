/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef INCLUDE_KERNEL_PHYS_HH__
#define INCLUDE_KERNEL_PHYS_HH__
#include <stdint.h>

namespace krnl {

struct PHYS_PTR {
    uintptr_t phys_addr;

    PHYS_PTR(uintptr_t phys_addr) : phys_addr(phys_addr) {}

#ifdef YJKERNEL_SOURCE
    void copy_to(void *dest, long len) const;
    void copy_from(void const *src, long len) const;
    void copy_from_phys(PHYS_PTR src, long len) const;
    void set(int byte, long len) const;
    uint8_t read8() const;
    uint16_t read16() const;
    uint32_t read32() const;
    void write8(uint8_t val) const;
    void write16(uint16_t val) const;
    void write32(uint32_t val) const;
#endif
};

} // namespace krnl

#endif

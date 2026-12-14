/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef INCLUDE_KERNEL_PHYS_HH__
#define INCLUDE_KERNEL_PHYS_HH__
#include <stdint.h>

namespace krnl {

/** Physical memory address. */
struct PHYS_PTR {
    uintptr_t addr; /**< Physical address in bytes. */

    /**
     * Creates a physical address from its byte address.
     * @param addr Physical address in bytes.
     */
    PHYS_PTR(uintptr_t addr) : addr(addr) {}

#ifdef YJKERNEL_SOURCE
    /**
     * Copies bytes from this physical address to a virtual memory buffer.
     * @param dest Destination buffer.
     * @param len Number of bytes to copy.
     */
    void copy_to(void *dest, long len) const;
    /**
     * Copies bytes from a virtual memory buffer to this physical address.
     * @param src Source buffer.
     * @param len Number of bytes to copy.
     */
    void copy_from(void const *src, long len) const;
    /**
     * Copies bytes from another physical address to this physical address.
     * @param src Source physical address.
     * @param len Number of bytes to copy.
     */
    void copy_from_phys(PHYS_PTR src, long len) const;
    /**
     * Fills the physical memory range beginning at this address.
     * @param byte Value written to each byte.
     * @param len Number of bytes to fill.
     */
    void set(int byte, long len) const;
    /** @return The 8-bit value at this physical address. */
    uint8_t read8() const;
    /** @return The 16-bit value at this physical address. */
    uint16_t read16() const;
    /** @return The 32-bit value at this physical address. */
    uint32_t read32() const;
    /**
     * Writes an 8-bit value to this physical address.
     * @param val Value to write.
     */
    void write8(uint8_t val) const;
    /**
     * Writes a 16-bit value to this physical address.
     * @param val Value to write.
     */
    void write16(uint16_t val) const;
    /**
     * Writes a 32-bit value to this physical address.
     * @param val Value to write.
     */
    void write32(uint32_t val) const;
#endif
};

} // namespace krnl

#endif

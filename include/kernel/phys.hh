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
};

#ifdef YJKERNEL_SOURCE

/** Copies bytes from physical memory to a virtual memory buffer. */
void phys_copy_in(void *dest, PHYS_PTR src, long len);
/** Copies bytes from a virtual memory buffer to physical memory. */
void phys_copy_out(PHYS_PTR dest, void const *src, long len);
/** Fills a physical memory range with a byte value. */
void phys_set(PHYS_PTR dest, int byte, long len);
/** Reads a value from physical memory. */
uint8_t phys_read8(PHYS_PTR at);
/** Reads a value from physical memory. */
uint16_t phys_read16(PHYS_PTR at);
/** Reads a value from physical memory. */
uint32_t phys_read32(PHYS_PTR at);
/** Writes a value to physical memory. */
void phys_write8(PHYS_PTR to, uint8_t val);
/** Writes a value to physical memory. */
void phys_write16(PHYS_PTR to, uint16_t val);
/** Writes a value to physical memory. */
void phys_write32(PHYS_PTR to, uint32_t val);
/** Copies bytes between physical memory ranges. */
void phys_copy(PHYS_PTR dest, PHYS_PTR src, long len);

#endif

} // namespace krnl

#endif

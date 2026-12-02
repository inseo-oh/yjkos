/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

/** @file */
#ifndef YJKERNEL_BOOT1_BOOT1_H__
#define YJKERNEL_BOOT1_BOOT1_H__

/** I/O port address. */
#include <stddef.h>
#include <stdint.h>

/** Protected-mode entry point called by boot1_asm.S. */
extern "C" void boot1_pm_main(void *program, size_t program_len, long memory_size);

typedef uint16_t PORT_ADDR;

/**
 * Writes an 8-bit value to a hardware I/O port.
 * @param port Address of the I/O port.
 * @param val Value to write.
 */
static inline void io_out8(PORT_ADDR port, uint8_t value) {
    __asm__ volatile("outb %%al, %%dx" ::"d"(port), "a"(value));
}

/**
 * Writes a 16-bit value to a hardware I/O port.
 * @param port Address of the I/O port.
 * @param val Value to write.
 */
static inline void io_out16(PORT_ADDR port, uint16_t value) {
    __asm__ volatile("out %%ax, %%dx" ::"d"(port), "a"(value));
}

/**
 * Writes a 32-bit value to a hardware I/O port.
 * @param port Address of the I/O port.
 * @param val Value to write.
 */
static inline void io_out32(PORT_ADDR port, uint32_t value) {
    __asm__ volatile("out %%eax, %%dx" ::"d"(port), "a"(value));
}

/**
 * Reads an 8-bit value from a hardware I/O port.
 * @param port Address of the I/O port.
 * @return Value read from the I/O port.
 */
static inline uint8_t io_in8(PORT_ADDR port) {
    uint8_t result = 0;
    __asm__ volatile("in %%dx, %%al" : "=a"(result) : "d"(port));
    return result;
}

/**
 * Reads a 16-bit value from a hardware I/O port.
 * @param port Address of the I/O port.
 * @return Value read from the I/O port.
 */
static inline uint16_t io_in16(PORT_ADDR port) {
    uint16_t result = 0;
    __asm__ volatile("in %%dx, %%ax" : "=a"(result) : "d"(port));
    return result;
}

/**
 * Reads a 32-bit value from a hardware I/O port.
 * @param port Address of the I/O port.
 * @return Value read from the I/O port.
 */
static inline uint32_t io_in32(PORT_ADDR port) {
    uint32_t result = 0;
    __asm__ volatile("in %%dx, %%eax" : "=a"(result) : "d"(port));
    return result;
}

/**
 * Reads a sequence of 16-bit values from an I/O port.
 * @param port Address of the I/O port.
 * @param buf Buffer to read values into. The buffer must hold `len` 16-bit values.
 * @param len Number of 16-bit values to read.
 */
static inline void io_in16_rep(PORT_ADDR port, void *buf, size_t len) {
    __asm__ volatile("rep insw" ::"d"(port), "D"(buf), "c"(len));
}

#endif

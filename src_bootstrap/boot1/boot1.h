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
typedef uint16_t PORT_ADDR;

/**
 * Writes an 8-bit value to a hardware I/O port.
 * @param port Address of the I/O port.
 * @param val Value to write.
 */
void io_out8(PORT_ADDR port, uint8_t val);

/**
 * Writes a 16-bit value to a hardware I/O port.
 * @param port Address of the I/O port.
 * @param val Value to write.
 */
void io_out16(PORT_ADDR port, uint16_t val);

/**
 * Writes a 32-bit value to a hardware I/O port.
 * @param port Address of the I/O port.
 * @param val Value to write.
 */
void io_out32(PORT_ADDR port, uint32_t val);

/**
 * Reads an 8-bit value from a hardware I/O port.
 * @param port Address of the I/O port.
 * @return Value read from the I/O port.
 */
uint8_t io_in8(PORT_ADDR port);

/**
 * Reads a 16-bit value from a hardware I/O port.
 * @param port Address of the I/O port.
 * @return Value read from the I/O port.
 */
uint16_t io_in16(PORT_ADDR port);

/**
 * Reads a 32-bit value from a hardware I/O port.
 * @param port Address of the I/O port.
 * @return Value read from the I/O port.
 */
uint32_t io_in32(PORT_ADDR port);

/**
 * Reads a sequence of 16-bit values from an I/O port.
 * @param port Address of the I/O port.
 * @param buf Buffer to read values into. The buffer must hold `len` 16-bit values.
 * @param len Number of 16-bit values to read.
 */
void io_in16_rep(PORT_ADDR port, void *buf, size_t len);

/** Hardware serial port configuration. */
typedef struct {
    long master_clock;   /**< Master clock of the serial port. */
    PORT_ADDR base_addr; /**< Base port address of the serial port. */
} SERIAL;

/**
 * Initializes the serial port and configures it to use the specified baud rate.
 * @param self Serial port to initialize.
 * @param baud_rate Baud rate to use.
 */
void serial_init(SERIAL *self, long baud_rate);

/**
 * Writes a byte to the serial port.
 * @param self Serial port to write to.
 * @param byte Byte to write.
 */
void serial_write_byte(SERIAL *self, int byte);

/**
 * Reads a byte from the serial port.
 * @param self Serial port to read from.
 * @return Byte read from the serial port.
 */
int serial_read_byte(SERIAL *self);

#endif
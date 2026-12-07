/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "boot1.hh"
#include <stdint.h>

/** @file */
#ifndef YJKERNEL_BOOT1_SERIAL_H__
#define YJKERNEL_BOOT1_SERIAL_H__

enum {
    REG_DATA = 0 /* When LCR.DLAB=0 */,
    REG_IER = 1 /* When LCR.DLAB=0 */,
    REG_DLL = 0 /* When LCR.DLAB=1 */,
    REG_DLH = 1 /* When LCR.DLAB=1 */,
    REG_IIR = 2,
    REG_LCR = 3,
    REG_MCR = 4,
    REG_LSR = 5,
    REG_MSR = 6,

    /* IER (Interrupt enable) *****************************************************/
    IER_FLAG_RX_AVAIL = (1 << 0),
    IER_FLAG_TX_EMPTY = (1 << 1),
    IER_FLAG_RX_STATUS = (1 << 2),
    IER_FLAG_MODEM_STATUS = (1 << 3),

    /* IIR (Interrupt identification) *********************************************/
    IIR_FLAG_NO_INT_PENDING = (1 << 0),
    IIR_FLAG_MODEM_STATUS = (0 << 1),
    IIR_FLAG_TX_EMPTY = (1 << 1),
    IIR_FLAG_RX_AVAIL = (2 << 1),
    IIR_FLAG_RX_STATUS = (3 << 1),

    /* LSR (Line status) **********************************************************/
    LSR_FLAG_DATA_READY = (1 << 0),
    LSR_FLAG_OVERRUN_ERR = (1 << 1),
    LSR_FLAG_PARITY_ERR = (1 << 2),
    LSR_FLAG_FRAMING_ERR = (1 << 3),
    LSR_FLAG_RECVED_BREAK = (1 << 4),
    LSR_FLAG_TX_HOLDING_REG_EMPTY = (1 << 5),
    LSR_FLAG_TX_SHIFT_REG_EMPTY = (1 << 6),

    /* MSR (Modem status) *********************************************************/
    MSR_FLAG_CTS_DELTA = (1 << 0),
    MSR_FLAG_DSR_DELTA = (1 << 1),
    MSR_FLAG_RI_TRAILING_EDGE = (1 << 2),
    MSR_FLAG_DCD_DELTA = (1 << 3),
    MSR_FLAG_CTS = (1 << 4),
    MSR_FLAG_DSR = (1 << 5),
    MSR_FLAG_RI = (1 << 6),
    MSR_FLAG_DCD = (1 << 7),

    /* LCR (Line control) *********************************************************/
    LCR_FLAG_WORD_LEN_FIVE = 0,
    LCR_FLAG_WORD_LEN_SIX = (1 << 0),
    LCR_FLAG_WORD_LEN_SEVEN = (2 << 0),
    LCR_FLAG_WORD_LEN_EIGHT = (3 << 0),

    /* When enabled: 5-bit -> 1.5 stop-bit, otherwise -> 2 stop-bit ***************/
    LCR_FLAG_MULTI_STOP_BITS = (1 << 2),
    LCR_FLAG_PARITY_ENABLE = (1 << 3),
    LCR_FLAG_PARITY_ODD = (0 << 4),
    LCR_FLAG_PARITY_EVEN = (1 << 4),

    /* Even parity . Parity is always 1, Odd parity . Parity is always 0 **********/
    LCR_FLAG_STICKY_PARITY = (1 << 5),

    /*
     * Enter break condition by pulling Tx low
     * (Receiving UART will see this as long stream of zeros)
     */
    LCR_FLAG_SET_BREAK = (1 << 6),
    LCR_FLAG_DLAB = (1 << 7) /* Divisor Latch Access Bit */,

    /* MCR (Modem control) ********************************************************/
    MCR_FLAG_DTR = (1 << 0),
    MCR_FLAG_RTS = (1 << 1),
    MCR_FLAG_OUT1 = (1 << 2),
    MCR_FLAG_OUT2 = (1 << 3),
    MCR_FLAG_LOOPBACK = (1 << 4)
};

/** Hardware serial port configuration. */
typedef struct {
    long master_clock;   /**< Master clock of the serial port. */
    PORT_ADDR base_addr; /**< Base port address of the serial port. */
} SERIAL;

static inline uint16_t serial_get_divisor(SERIAL const *self, long baud_rate) {
    return self->master_clock / baud_rate;
}
static inline void serial_write_reg(SERIAL const *self, int reg_index, int value) {
    IO_OUT8(self->base_addr + reg_index, value);
}
static inline int serial_read_reg(SERIAL const *self, int reg_index) {
    return IO_IN8(self->base_addr + reg_index);
}
static inline void serial_set_dlab(SERIAL const *self) {
    serial_write_reg(self, REG_LCR, serial_read_reg(self, REG_LCR) | LCR_FLAG_DLAB);
}
static inline void serial_clear_dlab(SERIAL const *self) {
    serial_write_reg(self, REG_LCR, serial_read_reg(self, REG_LCR) & ~LCR_FLAG_DLAB);
}
static inline void serial_write_ier(SERIAL const *self, int value) {
    serial_clear_dlab(self);
    serial_write_reg(self, REG_IER, value);
}
static inline void serial_write_dl(SERIAL const *self, long value) {
    serial_set_dlab(self);
    serial_write_reg(self, REG_DLL, value & 0xff);
    serial_write_reg(self, REG_DLH, (value >> 8) & 0xff);
}
static inline void serial_write_data(SERIAL const *self, int value) {
    serial_clear_dlab(self);
    serial_write_reg(self, REG_DATA, value);
}
static inline int serial_read_data(SERIAL const *self) {
    serial_clear_dlab(self);
    return serial_read_reg(self, REG_DATA);
}
static inline int serial_is_ready_to_send(SERIAL const *self) {
    return (serial_read_reg(self, REG_LSR) & LSR_FLAG_TX_HOLDING_REG_EMPTY) != 0;
}
static inline void serial_wait_lsr_ready_to_send(SERIAL const *self) {
    while (!serial_is_ready_to_send(self)) {
    }
}
static inline int serial_is_ready_to_recv(SERIAL const *self) {
    return (serial_read_reg(self, REG_LSR) & LSR_FLAG_DATA_READY) != 0;
}
static inline void serial_wait_lsr_ready_to_recv(SERIAL const *self) {
    while (!serial_is_ready_to_recv(self)) {
    }
}

/**
 * Initializes the serial port and configures it to use the specified baud rate.
 * @param self Serial port to initialize.
 * @param baud_rate Baud rate to use.
 */
static inline void serial_init(SERIAL *self, long baud_rate) {
    long divisor;

    self->master_clock = 0;
    self->base_addr = 0;
    self->base_addr = 0x3f8;
    self->master_clock = 115200;
    divisor = serial_get_divisor(self, baud_rate);
    serial_write_ier(self, 0);
    serial_write_reg(self, REG_MCR, MCR_FLAG_DTR | MCR_FLAG_RTS | MCR_FLAG_OUT1 | MCR_FLAG_OUT2);
    serial_write_dl(self, divisor);
    serial_write_reg(self, REG_LCR, LCR_FLAG_WORD_LEN_EIGHT);
}

/**
 * Writes a byte to the serial port.
 * @param self Serial port to write to.
 * @param byte Byte to write.
 */
static inline void serial_write_byte(SERIAL *self, int byte) {
    serial_wait_lsr_ready_to_send(self);
    serial_write_data(self, byte);
}

/**
 * Reads a byte from the serial port.
 * @param self Serial port to read from.
 * @return Byte read from the serial port.
 */
static inline int serial_read_byte(SERIAL *self) {
    serial_wait_lsr_ready_to_recv(self);
    return serial_read_data(self);
}

#endif
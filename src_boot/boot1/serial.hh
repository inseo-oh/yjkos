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

static const int reg_data = 0 /* When LCR.DLAB=0 */;
static const int reg_ier = 1  /* When LCR.DLAB=0 */;
static const int reg_dll = 0  /* When LCR.DLAB=1 */;
static const int reg_dlh = 1  /* When LCR.DLAB=1 */;
static const int reg_iir = 2;
static const int reg_lcr = 3;
static const int reg_mcr = 4;
static const int reg_lsr = 5;
static const int reg_msr = 6;

/* IER (Interrupt enable) *****************************************************/
static const int ier_flag_rx_avail = (1 << 0);
static const int ier_flag_tx_empty = (1 << 1);
static const int ier_flag_rx_status = (1 << 2);
static const int ier_flag_modem_status = (1 << 3);

/* IIR (Interrupt identification) *********************************************/
static const int iir_flag_no_int_pending = (1 << 0);
static const int iir_flag_modem_status = (0 << 1);
static const int iir_flag_tx_empty = (1 << 1);
static const int iir_flag_rx_avail = (2 << 1);
static const int iir_flag_rx_status = (3 << 1);

/* LSR (Line status) **********************************************************/
static const int lsr_flag_data_ready = (1 << 0);
static const int lsr_flag_overrun_err = (1 << 1);
static const int lsr_flag_parity_err = (1 << 2);
static const int lsr_flag_framing_err = (1 << 3);
static const int lsr_flag_recved_break = (1 << 4);
static const int lsr_flag_tx_holding_reg_empty = (1 << 5);
static const int lsr_flag_tx_shift_reg_empty = (1 << 6);

/* MSR (Modem status) *********************************************************/
static const int msr_flag_cts_delta = (1 << 0);
static const int msr_flag_dsr_delta = (1 << 1);
static const int msr_flag_ri_trailing_edge = (1 << 2);
static const int msr_flag_dcd_delta = (1 << 3);
static const int msr_flag_cts = (1 << 4);
static const int msr_flag_dsr = (1 << 5);
static const int msr_flag_ri = (1 << 6);
static const int msr_flag_dcd = (1 << 7);

/* LCR (Line control) *********************************************************/
static const int lcr_flag_word_len_five = 0;
static const int lcr_flag_word_len_six = (1 << 0);
static const int lcr_flag_word_len_seven = (2 << 0);
static const int lcr_flag_word_len_eight = (3 << 0);

/* When enabled: 5-bit -> 1.5 stop-bit, otherwise -> 2 stop-bit ***************/
static const int lcr_flag_multi_stop_bits = (1 << 2);
static const int lcr_flag_parity_enable = (1 << 3);
static const int lcr_flag_parity_odd = (0 << 4);
static const int lcr_flag_parity_even = (1 << 4);

/* Even parity . Parity is always 1, Odd parity . Parity is always 0 **********/
static const int lcr_flag_sticky_parity = (1 << 5);

/*
 * Enter break condition by pulling Tx low
 * (Receiving UART will see this as long stream of zeros)
 */
static const int lcr_flag_set_break = (1 << 6);
static const int lcr_flag_dlab = (1 << 7) /* Divisor Latch Access Bit */;

/* MCR (Modem control) ********************************************************/
static const int mcr_flag_dtr = (1 << 0);
static const int mcr_flag_rts = (1 << 1);
static const int mcr_flag_out1 = (1 << 2);
static const int mcr_flag_out2 = (1 << 3);
static const int mcr_flag_loopback = (1 << 4);

/** Hardware serial port configuration. */
typedef struct {
    long master_clock;   /**< Master clock of the serial port. */
    PORT_ADDR base_addr; /**< Base port address of the serial port. */
} SERIAL;

static inline uint16_t serial_get_divisor(SERIAL const *self, long baud_rate) {
    return self->master_clock / baud_rate;
}
static inline void serial_write_reg(SERIAL const *self, int reg_index, int value) {
    io_out8(self->base_addr + reg_index, value);
}
static inline int serial_read_reg(SERIAL const *self, int reg_index) {
    return io_in8(self->base_addr + reg_index);
}
static inline void serial_set_dlab(SERIAL const *self) {
    serial_write_reg(self, reg_lcr, serial_read_reg(self, reg_lcr) | lcr_flag_dlab);
}
static inline void serial_clear_dlab(SERIAL const *self) {
    serial_write_reg(self, reg_lcr, serial_read_reg(self, reg_lcr) & ~lcr_flag_dlab);
}
static inline void serial_write_ier(SERIAL const *self, int value) {
    serial_clear_dlab(self);
    serial_write_reg(self, reg_ier, value);
}
static inline void serial_write_dl(SERIAL const *self, long value) {
    serial_set_dlab(self);
    serial_write_reg(self, reg_dll, value & 0xff);
    serial_write_reg(self, reg_dlh, (value >> 8) & 0xff);
}
static inline void serial_write_data(SERIAL const *self, int value) {
    serial_clear_dlab(self);
    serial_write_reg(self, reg_data, value);
}
static inline int serial_read_data(SERIAL const *self) {
    serial_clear_dlab(self);
    return serial_read_reg(self, reg_data);
}
static inline int serial_is_ready_to_send(SERIAL const *self) {
    return (serial_read_reg(self, reg_lsr) & lsr_flag_tx_holding_reg_empty) != 0;
}
static inline void serial_wait_lsr_ready_to_send(SERIAL const *self) {
    while (!serial_is_ready_to_send(self)) {
    }
}
static inline int serial_is_ready_to_recv(SERIAL const *self) {
    return (serial_read_reg(self, reg_lsr) & lsr_flag_data_ready) != 0;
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
    serial_write_reg(self, reg_mcr, mcr_flag_dtr | mcr_flag_rts | mcr_flag_out1 | mcr_flag_out2);
    serial_write_dl(self, divisor);
    serial_write_reg(self, reg_lcr, lcr_flag_word_len_eight);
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
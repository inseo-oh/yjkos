/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <kernel/hal.hh>
#include <kernel/result.hh>
#include <stdint.h>
#include <toolbox/base.hh>
#include <toolbox/memory.hh>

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

static uint16_t get_divisor(krnl::hal::SERIAL const *self, long baud_rate) {
    return self->master_clock / baud_rate;
}
static void write_reg(krnl::hal::SERIAL const *self, int reg_index, int value) {
    krnl::hal::io_out8(self->base_addr + reg_index, value);
}
static int read_reg(krnl::hal::SERIAL const *self, int reg_index) {
    return krnl::hal::io_in8(self->base_addr + reg_index);
}
static void set_dlab(krnl::hal::SERIAL const *self) {
    write_reg(self, reg_lcr, read_reg(self, reg_lcr) | lcr_flag_dlab);
}
static void clear_dlab(krnl::hal::SERIAL const *self) {
    write_reg(self, reg_lcr, read_reg(self, reg_lcr) & ~lcr_flag_dlab);
}
static void write_ier(krnl::hal::SERIAL const *self, int value) {
    clear_dlab(self);
    write_reg(self, reg_ier, value);
}
static void write_dl(krnl::hal::SERIAL const *self, long value) {
    set_dlab(self);
    write_reg(self, reg_dll, value & 0xff);
    write_reg(self, reg_dlh, (value >> 8) & 0xff);
}
static void write_data(krnl::hal::SERIAL const *self, int value) {
    clear_dlab(self);
    write_reg(self, reg_data, value);
}
static int read_data(krnl::hal::SERIAL const *self) {
    clear_dlab(self);
    return read_reg(self, reg_data);
}
static int is_ready_to_send(krnl::hal::SERIAL const *self) {
    return (read_reg(self, reg_lsr) & lsr_flag_tx_holding_reg_empty) != 0;
}
static void wait_lsr_ready_to_send(krnl::hal::SERIAL const *self) {
    while (!is_ready_to_send(self)) {
    }
}
static krnl::RESULT try_wait_lsr_ready_to_send_timeout(krnl::hal::SERIAL const *self, int max_attempts) {
    int i;
    for (i = 0; i < max_attempts; i++) {
        if (is_ready_to_send(self)) {
            return krnl::RESULT_OK;
        }
    }
    return krnl::RESULT_ERR_TIMEOUT;
}
static int is_ready_to_recv(krnl::hal::SERIAL const *self) {
    return (read_reg(self, reg_lsr) & lsr_flag_data_ready) != 0;
}
static void wait_lsr_ready_to_recv(krnl::hal::SERIAL const *self) {
    while (!is_ready_to_recv(self)) {
    }
}
krnl::RESULT krnl::hal::serial_try_run_loopback_test(krnl::hal::SERIAL const *self) {
    int old_mcr;
    long waited_counter;
    krnl::RESULT result;

    old_mcr = read_reg(self, reg_mcr);
    write_reg(self, reg_mcr, old_mcr | mcr_flag_loopback);
    if ((read_reg(self, reg_mcr) & mcr_flag_loopback) == 0) {
        /* MCR Write failed */
        result = krnl::RESULT_ERR_IO;
        goto out;
    }
    result = try_wait_lsr_ready_to_send_timeout(self, 500000);
    if (result != krnl::RESULT_OK) {
        /* loopback transmit timeout */
        goto out;
    }
    if (is_ready_to_recv(self)) {
        read_data(self);
    }
    write_data(self, 0x69);
    waited_counter = 0;
    while (!is_ready_to_recv(self)) {
        if (waited_counter >= 500000) {
            /* loopback response timeout */
            result = krnl::RESULT_ERR_TIMEOUT;
            goto out;
        }
        waited_counter += 1;
    }
    if (read_data(self) != 0x69) {
        /* loopback data mismatch" */
        result = krnl::RESULT_ERR_IO;
        goto out;
    }
out:
    write_reg(self, reg_mcr, old_mcr);
    return result;
}

void krnl::hal::serial_init(krnl::hal::SERIAL *self, long baud_rate) {
    long divisor;

    tb::memory::set(self, 0, sizeof(*self));
    self->base_addr = 0x3f8;
    self->master_clock = 115200;
    divisor = get_divisor(self, baud_rate);
    write_ier(self, 0);
    write_reg(self, reg_mcr, mcr_flag_dtr | mcr_flag_rts | mcr_flag_out1 | mcr_flag_out2);
    write_dl(self, divisor);
    write_reg(self, reg_lcr, lcr_flag_word_len_eight);
}
void krnl::hal::serial_write_byte(krnl::hal::SERIAL *self, int byte) {
    wait_lsr_ready_to_send(self);
    write_data(self, byte);
}
int krnl::hal::serial_read_byte(krnl::hal::SERIAL *self) {
    wait_lsr_ready_to_recv(self);
    return read_data(self);
}

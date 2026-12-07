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

static uint16_t get_divisor(krnl::hal::SERIAL const *self, long baud_rate) {
    return self->master_clock / baud_rate;
}
static void write_reg(krnl::hal::SERIAL const *self, int reg_index, int value) {
    krnl::hal::IO_OUT8(self->base_addr + reg_index, value);
}
static int read_reg(krnl::hal::SERIAL const *self, int reg_index) {
    return krnl::hal::IO_IN8(self->base_addr + reg_index);
}
static void set_dlab(krnl::hal::SERIAL const *self) {
    write_reg(self, REG_LCR, read_reg(self, REG_LCR) | LCR_FLAG_DLAB);
}
static void clear_dlab(krnl::hal::SERIAL const *self) {
    write_reg(self, REG_LCR, read_reg(self, REG_LCR) & ~LCR_FLAG_DLAB);
}
static void write_ier(krnl::hal::SERIAL const *self, int value) {
    clear_dlab(self);
    write_reg(self, REG_IER, value);
}
static void write_dl(krnl::hal::SERIAL const *self, long value) {
    set_dlab(self);
    write_reg(self, REG_DLL, value & 0xff);
    write_reg(self, REG_DLH, (value >> 8) & 0xff);
}
static void write_data(krnl::hal::SERIAL const *self, int value) {
    clear_dlab(self);
    write_reg(self, REG_DATA, value);
}
static int read_data(krnl::hal::SERIAL const *self) {
    clear_dlab(self);
    return read_reg(self, REG_DATA);
}
static int is_ready_to_send(krnl::hal::SERIAL const *self) {
    return (read_reg(self, REG_LSR) & LSR_FLAG_TX_HOLDING_REG_EMPTY) != 0;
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
    return (read_reg(self, REG_LSR) & LSR_FLAG_DATA_READY) != 0;
}
static void wait_lsr_ready_to_recv(krnl::hal::SERIAL const *self) {
    while (!is_ready_to_recv(self)) {
    }
}
krnl::RESULT krnl::hal::serial_try_run_loopback_test(krnl::hal::SERIAL const *self) {
    int old_mcr;
    long waited_counter;
    krnl::RESULT result;

    old_mcr = read_reg(self, REG_MCR);
    write_reg(self, REG_MCR, old_mcr | MCR_FLAG_LOOPBACK);
    if ((read_reg(self, REG_MCR) & MCR_FLAG_LOOPBACK) == 0) {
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
    write_reg(self, REG_MCR, old_mcr);
    return result;
}

void krnl::hal::serial_init(krnl::hal::SERIAL *self, long baud_rate) {
    long divisor;

    tb::memory::set(self, 0, sizeof(*self));
    self->base_addr = 0x3f8;
    self->master_clock = 115200;
    divisor = get_divisor(self, baud_rate);
    write_ier(self, 0);
    write_reg(self, REG_MCR, MCR_FLAG_DTR | MCR_FLAG_RTS | MCR_FLAG_OUT1 | MCR_FLAG_OUT2);
    write_dl(self, divisor);
    write_reg(self, REG_LCR, LCR_FLAG_WORD_LEN_EIGHT);
}
void krnl::hal::serial_write_byte(krnl::hal::SERIAL *self, int byte) {
    wait_lsr_ready_to_send(self);
    write_data(self, byte);
}
int krnl::hal::serial_read_byte(krnl::hal::SERIAL *self) {
    wait_lsr_ready_to_recv(self);
    return read_data(self);
}

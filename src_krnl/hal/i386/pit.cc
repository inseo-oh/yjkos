/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "internal.hh"
#include <kernel/hal.hh>
#include <kernel/kernel.hh>
#include <kernel/tasks.hh>
#include <stdint.h>

#define PIT_CH0_DATA_PORT 0x40
#define PIT_MODE_PORT 0x43

#define PIT_FREQ 1193182

#define PIT_MODE_FLAG_SELECT_CH0 (0 << 6)     /* Channel select (Bit 7:6) */
#define PIT_MODE_FLAG_ACCESS_LSB_MSB (3 << 4) /* Access mode (Bit 5:4) */
#define PIT_MODE_FLAG_OP_RATEGEN (2 << 1)     /* Operation mode (Bit 3:1) */
#define PIT_MODE_FLAG_BINMODE (0 << 1)        /* Binary/BCD mode (Bit 0) */

#define PIT_IRQ 0
#define FREQ_MILLIS 1

static bool s_first_irq_logged;

static uint16_t counter_value_from_hz(long hz) {
    return (PIT_FREQ / hz);
}

static long hz_from_millis(long millis) {
    return 1000 / millis;
}

static uint16_t counter_from_millis(long millis) {
    return counter_value_from_hz(hz_from_millis(millis));
}

static void short_internal_delay() {
    hal_io_in8(PIT_MODE_PORT);
}

static void irq_handler(int irq_num) {
    (void)irq_num;
    if (!s_first_irq_logged) {
        tb_printf("PIT: first IRQ entered; scheduling.\n");
        s_first_irq_logged = true;
    }
    ticktime_increment();
    sched_schedule();
}

void hal_i386_pit_init() {
    enter_critical_section();
    hal_i386_pic_mask_irq(PIT_IRQ);
    uint16_t init_counter = counter_from_millis(FREQ_MILLIS);
    hal_io_out8(
        PIT_MODE_PORT,
        PIT_MODE_FLAG_SELECT_CH0 | PIT_MODE_FLAG_ACCESS_LSB_MSB | PIT_MODE_FLAG_OP_RATEGEN | PIT_MODE_FLAG_BINMODE);
    hal_io_out8(PIT_CH0_DATA_PORT, init_counter);
    short_internal_delay();
    hal_io_out8(PIT_CH0_DATA_PORT, init_counter >> 8);
    hal_i386_pic_register_irq_handler(PIT_IRQ, irq_handler);
    hal_i386_pic_unmask_irq(PIT_IRQ);
    leave_critical_section();
}

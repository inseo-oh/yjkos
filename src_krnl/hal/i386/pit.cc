/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "internal.hh"
#include <kernel/hal.hh>
#include <kernel/core.hh>
#include <kernel/tasks/sched.hh>
#include <stdint.h>

static const int pit_ch0_data_port = 0x40;
static const int pit_mode_port = 0x43;

static const int pit_freq = 1193182;

static const int pit_mode_flag_select_ch0 = (0 << 6)     /* Channel select (Bit 7:6) */;
static const int pit_mode_flag_access_lsb_msb = (3 << 4) /* Access mode (Bit 5:4) */;
static const int pit_mode_flag_op_rategen = (2 << 1)     /* Operation mode (Bit 3:1) */;
static const int pit_mode_flag_binmode = (0 << 1)        /* Binary/BCD mode (Bit 0) */;

static const int pit_irq = 0;
static const int freq_millis = 1;

static uint16_t counter_value_from_hz(long hz) {
    return (pit_freq / hz);
}

static long hz_from_millis(long millis) {
    return 1000 / millis;
}

static uint16_t counter_from_millis(long millis) {
    return counter_value_from_hz(hz_from_millis(millis));
}

static void short_internal_delay() {
    krnl::hal::io_in8(pit_mode_port);
}

static void irq_handler(int irq_num) {
    (void)irq_num;
    krnl::increment_ticktime();
    krnl::sched::schedule();
}

void krnl::hal::i386_pit_init() {
    enter_critical_section();
    krnl::hal::i386_pic_mask_irq(pit_irq);
    uint16_t init_counter = counter_from_millis(freq_millis);
    krnl::hal::io_out8(
        pit_mode_port,
        pit_mode_flag_select_ch0 | pit_mode_flag_access_lsb_msb | pit_mode_flag_op_rategen | pit_mode_flag_binmode);
    krnl::hal::io_out8(pit_ch0_data_port, init_counter);
    short_internal_delay();
    krnl::hal::io_out8(pit_ch0_data_port, init_counter >> 8);
    krnl::hal::i386_pic_register_irq_handler(pit_irq, irq_handler);
    krnl::hal::i386_pic_unmask_irq(pit_irq);
    leave_critical_section();
}

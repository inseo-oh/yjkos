/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "internal.hh"
#include <kernel/hal.hh>
#include <kernel/result.hh>
#include <kernel/traps.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.hh>
#include <toolbox/base.hh>
#include <vector.hh>

static const int cmd_port_master = 0x20;
static const int data_port_master = 0x21;
static const int cmd_port_slave = 0xa0;
static const int data_port_slave = 0xa1;

static const int cmd_read_irr = 0x0a;
static const int cmd_read_isr = 0x0b;
static const int cmd_eoi = 0x20;

static const int slavepin_on_master = 2;
static const int irqs_per_pic = 8;
static const int irqs_total = (irqs_per_pic * 2);
static const int pic_vector_base = 0x20;

static const int pic_icw1_flag_icw4 = (1 << 0);
static const int pic_icw1_flag_init = (1 << 4);
static const int pic_icw4_flag_8086_mode = (1 << 0);

static uint16_t read_irq_reg(int read_cmd) {
    krnl::hal::io_out8(cmd_port_master, read_cmd);
    krnl::hal::io_out8(cmd_port_slave, read_cmd);
    return ((uint16_t)krnl::hal::io_in8(cmd_port_slave) << 8) | krnl::hal::io_in8(cmd_port_master);
}
static uint16_t read_irr() {
    return read_irq_reg(cmd_read_irr);
}
static uint16_t read_isr() {
    return read_irq_reg(cmd_read_isr);
}
static uint16_t get_irq_mask() {
    uint16_t master_mask = krnl::hal::io_in8(data_port_master);
    uint16_t slave_mask = krnl::hal::io_in8(data_port_slave);
    return ((slave_mask) << 8) | master_mask;
}
static void set_irq_mask(uint16_t mask) {
    krnl::hal::io_out8(data_port_master, mask);
    krnl::hal::io_out8(data_port_slave, (mask >> 8));
}
static bool check_spurious_irq(int irq) {
    bool is_real = (read_isr() & (1 << irq)) != 0;
    if (irq == 7) {
        if (!is_real) {
            tb_printf("pic: spurious IRQ %d received", irq);
        }
        return !is_real;
    }
    if (irq == 15) {
        if (!is_real) {
            tb_printf("pic: spurious IRQ %d received", irq);
            /*
             * If spurious IRQ occured on the slave PIC, master PIC has no idea that it is spurious at all.
             * So we must send EOI to the master.
             */
            krnl::hal::i386_pic_send_eoi(slavepin_on_master);
        }
        return !is_real;
    }
    return false;
}
void krnl::hal::i386_pic_send_eoi(int irq) {
    if (irqs_per_pic <= irq) {
        krnl::hal::io_out8(cmd_port_slave, cmd_eoi);
    }
    krnl::hal::io_out8(cmd_port_master, cmd_eoi);
}
bool krnl::hal::i386_pic_is_irq_masked(int irq) {
    return (get_irq_mask() & (1 << irq)) != 0;
}
void krnl::hal::i386_pic_mask_irq(int irq) {
    set_irq_mask(get_irq_mask() | (1 << irq));
}
void krnl::hal::i386_pic_unmask_irq(int irq) {
    set_irq_mask(get_irq_mask() & ~(1 << irq));
}

typedef struct {
    tb::VECTOR<krnl::hal::HAL_I386_IRQ_HANDLER *> handlers;
} IRQ_CONTEXT;

static IRQ_CONTEXT s_irq_contexts[irqs_total];
static uint32_t s_irq_state;

static void irq_trap_handler(int trap_num, krnl::hal::TRAP_FRAME *frame) {
    (void)frame;
    int irq_num = (trap_num - pic_vector_base);
    tb_assert(irq_num < irqs_total);
    bool is_suprious_irq = check_spurious_irq(irq_num);
    if (!is_suprious_irq) {
        krnl::hal::i386_pic_send_eoi(irq_num);
    }
    IRQ_CONTEXT const *irq_ctx = &s_irq_contexts[irq_num];
    s_irq_state |= 1U << irq_num;
    if (irq_ctx->handlers.len() != 0) {
        for (long i = 0; i < irq_ctx->handlers.len(); i++) {
            irq_ctx->handlers[i](irq_num);
        }
    }
}
uint32_t krnl::hal::pic_poll_irq(uint32_t irq_mask) {
    uint32_t res = s_irq_state & irq_mask;
    s_irq_state &= ~irq_mask;
    return res;
}

void krnl::hal::i386_pic_init(void) {
    /* ICW1 *******************************************************************/
    krnl::hal::io_out8(cmd_port_master, pic_icw1_flag_init | pic_icw1_flag_icw4);
    krnl::hal::io_out8(cmd_port_slave, pic_icw1_flag_init | pic_icw1_flag_icw4);
    /* ICW2 *******************************************************************/
    krnl::hal::io_out8(data_port_master, pic_vector_base);
    krnl::hal::io_out8(data_port_slave, pic_vector_base + irqs_per_pic);
    /* ICW3 *******************************************************************/
    krnl::hal::io_out8(data_port_master, 1 << slavepin_on_master);
    krnl::hal::io_out8(data_port_slave, slavepin_on_master);
    /* ICW4 *******************************************************************/
    krnl::hal::io_out8(data_port_master, pic_icw4_flag_8086_mode);
    krnl::hal::io_out8(data_port_slave, pic_icw4_flag_8086_mode);
    /* Setup handlers *********************************************************/
    for (int i = 0; i < 8; i++) {
        krnl::traps_register_handler(pic_vector_base + i, irq_trap_handler);
        krnl::traps_register_handler(pic_vector_base + irqs_per_pic + i, irq_trap_handler);
    }
    /* Disable IRQs except for IRQ2(which is connected to slave PIC) **********/
    set_irq_mask(~(1 << 2));
}

krnl::RESULT krnl::hal::i386_pic_register_irq_handler(int irq_num, krnl::hal::HAL_I386_IRQ_HANDLER *handler) {
    enter_critical_section();
    tb_assert(irq_num < irqs_total);
    IRQ_CONTEXT *irq_ctx = &s_irq_contexts[irq_num];
    krnl::RESULT res = irq_ctx->handlers.push(&handler);
    leave_critical_section();
    return res;
}

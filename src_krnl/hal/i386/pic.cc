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

enum {
    CMD_PORT_MASTER = 0x20,
    DATA_PORT_MASTER = 0x21,
    CMD_PORT_SLAVE = 0xa0,
    DATA_PORT_SLAVE = 0xa1,

    CMD_READ_IRR = 0x0a,
    CMD_READ_ISR = 0x0b,
    CMD_EOI = 0x20,

    SLAVEPIN_ON_MASTER = 2,
    IRQS_PER_PIC = 8,
    IRQS_TOTAL = (IRQS_PER_PIC * 2),
    PIC_VECTOR_BASE = 0x20,

    PIC_ICW1_FLAG_ICW4 = (1 << 0),
    PIC_ICW1_FLAG_INIT = (1 << 4),
    PIC_ICW4_FLAG_8086_MODE = (1 << 0)
};

static uint16_t read_irq_reg(int read_cmd) {
    krnl::hal::io_out8(CMD_PORT_MASTER, read_cmd);
    krnl::hal::io_out8(CMD_PORT_SLAVE, read_cmd);
    return ((uint16_t)krnl::hal::io_in8(CMD_PORT_SLAVE) << 8) | krnl::hal::io_in8(CMD_PORT_MASTER);
}
static uint16_t read_irr() {
    return read_irq_reg(CMD_READ_IRR);
}
static uint16_t read_isr() {
    return read_irq_reg(CMD_READ_ISR);
}
static uint16_t get_irq_mask() {
    uint16_t master_mask = krnl::hal::io_in8(DATA_PORT_MASTER);
    uint16_t slave_mask = krnl::hal::io_in8(DATA_PORT_SLAVE);
    return ((slave_mask) << 8) | master_mask;
}
static void set_irq_mask(uint16_t mask) {
    krnl::hal::io_out8(DATA_PORT_MASTER, mask);
    krnl::hal::io_out8(DATA_PORT_SLAVE, (mask >> 8));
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
            krnl::hal::i386_pic_send_eoi(SLAVEPIN_ON_MASTER);
        }
        return !is_real;
    }
    return false;
}
void krnl::hal::i386_pic_send_eoi(int irq) {
    if (IRQS_PER_PIC <= irq) {
        krnl::hal::io_out8(CMD_PORT_SLAVE, CMD_EOI);
    }
    krnl::hal::io_out8(CMD_PORT_MASTER, CMD_EOI);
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

struct IRQ_HANDLER_LIST {
    tb::VECTOR<krnl::hal::HAL_I386_IRQ_HANDLER *> handlers;
};

static IRQ_HANDLER_LIST s_irq_handler_lists[IRQS_TOTAL];
static uint32_t s_pending_irq_mask;

static void irq_trap_handler(int trap_num, krnl::hal::TRAP_FRAME *frame) {
    (void)frame;
    int irq_num = (trap_num - PIC_VECTOR_BASE);
    tb_assert(irq_num < IRQS_TOTAL);
    bool is_spurious_irq = check_spurious_irq(irq_num);
    if (!is_spurious_irq) {
        krnl::hal::i386_pic_send_eoi(irq_num);
    }
    IRQ_HANDLER_LIST const *handler_list = &s_irq_handler_lists[irq_num];
    s_pending_irq_mask |= 1U << irq_num;
    if (handler_list->handlers.len() != 0) {
        for (long i = 0; i < handler_list->handlers.len(); i++) {
            handler_list->handlers[i](irq_num);
        }
    }
}
uint32_t krnl::hal::pic_poll_irq(uint32_t irq_mask) {
    uint32_t res = s_pending_irq_mask & irq_mask;
    s_pending_irq_mask &= ~irq_mask;
    return res;
}

void krnl::hal::i386_pic_init(void) {
    /* ICW1 *******************************************************************/
    krnl::hal::io_out8(CMD_PORT_MASTER, PIC_ICW1_FLAG_INIT | PIC_ICW1_FLAG_ICW4);
    krnl::hal::io_out8(CMD_PORT_SLAVE, PIC_ICW1_FLAG_INIT | PIC_ICW1_FLAG_ICW4);
    /* ICW2 *******************************************************************/
    krnl::hal::io_out8(DATA_PORT_MASTER, PIC_VECTOR_BASE);
    krnl::hal::io_out8(DATA_PORT_SLAVE, PIC_VECTOR_BASE + IRQS_PER_PIC);
    /* ICW3 *******************************************************************/
    krnl::hal::io_out8(DATA_PORT_MASTER, 1 << SLAVEPIN_ON_MASTER);
    krnl::hal::io_out8(DATA_PORT_SLAVE, SLAVEPIN_ON_MASTER);
    /* ICW4 *******************************************************************/
    krnl::hal::io_out8(DATA_PORT_MASTER, PIC_ICW4_FLAG_8086_MODE);
    krnl::hal::io_out8(DATA_PORT_SLAVE, PIC_ICW4_FLAG_8086_MODE);
    /* Setup handlers *********************************************************/
    for (int i = 0; i < 8; i++) {
        krnl::traps_register_handler(PIC_VECTOR_BASE + i, irq_trap_handler);
        krnl::traps_register_handler(PIC_VECTOR_BASE + IRQS_PER_PIC + i, irq_trap_handler);
    }
    /* Disable IRQs except for IRQ2(which is connected to slave PIC) **********/
    set_irq_mask(~(1 << 2));
}

krnl::RESULT krnl::hal::i386_pic_register_irq_handler(int irq_num, krnl::hal::HAL_I386_IRQ_HANDLER *handler) {
    enter_critical_section();
    tb_assert(irq_num < IRQS_TOTAL);
    IRQ_HANDLER_LIST *handler_list = &s_irq_handler_lists[irq_num];
    krnl::RESULT res = handler_list->handlers.push(&handler);
    leave_critical_section();
    return res;
}

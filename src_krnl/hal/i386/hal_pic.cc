/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "hal_ext.hh"
#include <kernel/hal.hh>
#include <kernel/kernel.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox.hh>

#define CMD_PORT_MASTER 0x20
#define DATA_PORT_MASTER 0x21
#define CMD_PORT_SLAVE 0xa0
#define DATA_PORT_SLAVE 0xa1

#define CMD_READ_IRR 0x0a
#define CMD_READ_ISR 0x0b
#define CMD_EOI 0x20

#define SLAVEPIN_ON_MASTER 2
#define IRQS_PER_PIC 8
#define IRQS_TOTAL (IRQS_PER_PIC * 2)
#define PIC_VECTOR_BASE 0x20

#define PIC_ICW1_FLAG_ICW4 (1 << 0)
#define PIC_ICW1_FLAG_INIT (1 << 4)
#define PIC_ICW4_FLAG_8086MODE (1 << 0)

static uint16_t read_irq_reg(int read_cmd) {
    hal_io_out8(CMD_PORT_MASTER, read_cmd);
    hal_io_out8(CMD_PORT_SLAVE, read_cmd);
    return ((uint16_t)hal_io_in8(CMD_PORT_SLAVE) << 8) | hal_io_in8(CMD_PORT_MASTER);
}
static uint16_t read_irr() {
    return read_irq_reg(CMD_READ_IRR);
}
static uint16_t read_isr() {
    return read_irq_reg(CMD_READ_ISR);
}
static uint16_t get_irq_mask() {
    uint16_t master_mask = hal_io_in8(DATA_PORT_MASTER);
    uint16_t slave_mask = hal_io_in8(DATA_PORT_SLAVE);
    return ((slave_mask) << 8) | master_mask;
}
static void set_irq_mask(uint16_t mask) {
    hal_io_out8(DATA_PORT_MASTER, mask);
    hal_io_out8(DATA_PORT_SLAVE, (mask >> 8));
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
            hal_i386_pic_send_eoi(SLAVEPIN_ON_MASTER);
        }
        return !is_real;
    }
    return false;
}
void hal_i386_pic_send_eoi(int irq) {
    if (IRQS_PER_PIC <= irq) {
        hal_io_out8(CMD_PORT_SLAVE, CMD_EOI);
    }
    hal_io_out8(CMD_PORT_MASTER, CMD_EOI);
}
bool hal_i386_pic_is_irq_masked(int irq) {
    return (get_irq_mask() & (1 << irq)) != 0;
}
void hal_i386_pic_mask_irq(int irq) {
    set_irq_mask(get_irq_mask() | (1 << irq));
}
void hal_i386_pic_unmask_irq(int irq) {
    set_irq_mask(get_irq_mask() & ~(1 << irq));
}

typedef struct {
    HAL_I386_IRQ_HANDLER *handlers;
    long handlers_len;
} IRQ_CONTEXT;

static IRQ_CONTEXT s_irq_contexts[IRQS_TOTAL];

static void irq_trap_handler(int trap_num, HAL_TRAP_FRAME *frame) {
    (void)frame;
    int irq_num = (trap_num - PIC_VECTOR_BASE);
    tb_assert(irq_num < IRQS_TOTAL);
    bool is_suprious_irq = check_spurious_irq(irq_num);
    if (!is_suprious_irq) {
        hal_i386_pic_send_eoi(irq_num);
    }
    IRQ_CONTEXT const *irq_ctx = &s_irq_contexts[irq_num];
    if (irq_ctx->handlers == NULL) {
        tb_printf("no IRQ handler registered for IRQ %d\n", irq_num);
    } else {
        for (long i = 0; i < irq_ctx->handlers_len; i++) {
            irq_ctx->handlers[i](irq_num);
        }
    }
}

void hal_i386_pic_init(void) {
    /* ICW1 *******************************************************************/
    hal_io_out8(CMD_PORT_MASTER, PIC_ICW1_FLAG_INIT | PIC_ICW1_FLAG_ICW4);
    hal_io_out8(CMD_PORT_SLAVE, PIC_ICW1_FLAG_INIT | PIC_ICW1_FLAG_ICW4);
    /* ICW2 *******************************************************************/
    hal_io_out8(DATA_PORT_MASTER, PIC_VECTOR_BASE);
    hal_io_out8(DATA_PORT_SLAVE, PIC_VECTOR_BASE + IRQS_PER_PIC);
    /* ICW3 *******************************************************************/
    hal_io_out8(DATA_PORT_MASTER, 1 << SLAVEPIN_ON_MASTER);
    hal_io_out8(DATA_PORT_SLAVE, SLAVEPIN_ON_MASTER);
    /* ICW4 *******************************************************************/
    hal_io_out8(DATA_PORT_MASTER, PIC_ICW4_FLAG_8086MODE);
    hal_io_out8(DATA_PORT_SLAVE, PIC_ICW4_FLAG_8086MODE);
    /* Setup handlers *********************************************************/
    for (int i = 0; i < 8; i++) {
        traps_register_handler(PIC_VECTOR_BASE + i, irq_trap_handler);
        traps_register_handler(PIC_VECTOR_BASE + IRQS_PER_PIC + i, irq_trap_handler);
    }
    /* Disable IRQs except for IRQ2(which is connected to slave PIC) **********/
    set_irq_mask(~(1 << 2));
}

RESULT hal_i386_pic_register_irq_handler(int irq_num, HAL_I386_IRQ_HANDLER handler) {
    enter_critical_section();
    tb_assert(irq_num < IRQS_TOTAL);
    IRQ_CONTEXT *irq_ctx = &s_irq_contexts[irq_num];
    HAL_I386_IRQ_HANDLER *new_handlers = static_cast<HAL_I386_IRQ_HANDLER *>(krealloc_array(irq_ctx->handlers, sizeof(*new_handlers), irq_ctx->handlers_len + 1));
    if (new_handlers == NULL) {
        return RESULT_ERR_NOT_ENOUGH_MEMORY;
    }
    irq_ctx->handlers = new_handlers;
    irq_ctx->handlers_len++;
    irq_ctx->handlers[irq_ctx->handlers_len - 1] = handler;
    leave_critical_section();
    return RESULT_OK;
}

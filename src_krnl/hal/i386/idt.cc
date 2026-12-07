/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "asm/intr_ent.hh"
#include "internal.hh"
#include <stdint.h>
#include <toolbox/base.hh>
#include <toolbox/memory.hh>

/* Gate descriptor (GD for short below) ****************************************/

typedef struct {
    uint16_t offset_b15_to_b0;
    uint16_t segment_selector;
    uint8_t _reserved0, flags;
    uint16_t offset_b31_to_b16;
} __attribute__((aligned(4))) GATE_DESCRIPTOR;

static const int gd_flag_type_int32 = (0xe << 0)  /* Type = Interrupt(32-bit) */;
static const int gd_flag_type_trap32 = (0xf << 0) /* Type = Trap(32-bit) */;
static const int gd_flag_dpl0 = (0 << 5)          /* DPL=0 */;
static const int gd_flag_dpl1 = (1 << 5)          /* DPL=1 */;
static const int gd_flag_dpl2 = (2 << 5)          /* DPL=2 */;
static const int gd_flag_dpl3 = (3 << 5)          /* DPL=3 */;
static const int gd_flag_p = (1 << 7)             /* Present? */;

static GATE_DESCRIPTOR make_gate_descriptor(uint32_t offset, uint8_t flags) {
    GATE_DESCRIPTOR res;
    tb::memory::set(&res, 0, sizeof(res));
    res.offset_b15_to_b0 = offset & 0xffff;
    res.segment_selector = krnl::hal::hal_i386_gdt_kernel_cs;
    res.flags = flags;
    res.offset_b31_to_b16 = (offset >> 16) & 0xffff;
    return res;
}

/* Handlers *******************************************************************/

typedef void(HANDLER)(void);

static HANDLER *KERNEL_TRAPS[32] = {
    hal_i386_isr_exception0_entry,
    hal_i386_isr_exception1_entry,
    hal_i386_isr_exception2_entry,
    hal_i386_isr_exception3_entry,
    hal_i386_isr_exception4_entry,
    hal_i386_isr_exception5_entry,
    hal_i386_isr_exception6_entry,
    hal_i386_isr_exception7_entry,
    hal_i386_isr_exception8_entry,
    hal_i386_isr_exception9_entry,
    hal_i386_isr_exception10_entry,
    hal_i386_isr_exception11_entry,
    hal_i386_isr_exception12_entry,
    hal_i386_isr_exception13_entry,
    hal_i386_isr_exception14_entry,
    hal_i386_isr_exception15_entry,
    hal_i386_isr_exception16_entry,
    hal_i386_isr_exception17_entry,
    hal_i386_isr_exception18_entry,
    hal_i386_isr_exception19_entry,
    hal_i386_isr_exception20_entry,
    hal_i386_isr_exception21_entry,
    hal_i386_isr_exception22_entry,
    hal_i386_isr_exception23_entry,
    hal_i386_isr_exception24_entry,
    hal_i386_isr_exception25_entry,
    hal_i386_isr_exception26_entry,
    hal_i386_isr_exception27_entry,
    hal_i386_isr_exception28_entry,
    hal_i386_isr_exception29_entry,
    hal_i386_isr_exception30_entry,
    hal_i386_isr_exception31_entry,
};

static HANDLER *KERNEL_INTERRUPT_HANDLERS[] = {
    hal_i386_isr_interrupt32_entry,
    hal_i386_isr_interrupt33_entry,
    hal_i386_isr_interrupt34_entry,
    hal_i386_isr_interrupt35_entry,
    hal_i386_isr_interrupt36_entry,
    hal_i386_isr_interrupt37_entry,
    hal_i386_isr_interrupt38_entry,
    hal_i386_isr_interrupt39_entry,
    hal_i386_isr_interrupt40_entry,
    hal_i386_isr_interrupt41_entry,
    hal_i386_isr_interrupt42_entry,
    hal_i386_isr_interrupt43_entry,
    hal_i386_isr_interrupt44_entry,
    hal_i386_isr_interrupt45_entry,
    hal_i386_isr_interrupt46_entry,
    hal_i386_isr_interrupt47_entry,
    hal_i386_isr_interrupt48_entry,
    hal_i386_isr_interrupt49_entry,
    hal_i386_isr_interrupt50_entry,
    hal_i386_isr_interrupt51_entry,
    hal_i386_isr_interrupt52_entry,
    hal_i386_isr_interrupt53_entry,
    hal_i386_isr_interrupt54_entry,
    hal_i386_isr_interrupt55_entry,
    hal_i386_isr_interrupt56_entry,
    hal_i386_isr_interrupt57_entry,
    hal_i386_isr_interrupt58_entry,
    hal_i386_isr_interrupt59_entry,
    hal_i386_isr_interrupt60_entry,
    hal_i386_isr_interrupt61_entry,
    hal_i386_isr_interrupt62_entry,
    hal_i386_isr_interrupt63_entry,
    hal_i386_isr_interrupt64_entry,
    hal_i386_isr_interrupt65_entry,
    hal_i386_isr_interrupt66_entry,
    hal_i386_isr_interrupt67_entry,
    hal_i386_isr_interrupt68_entry,
    hal_i386_isr_interrupt69_entry,
    hal_i386_isr_interrupt70_entry,
    hal_i386_isr_interrupt71_entry,
    hal_i386_isr_interrupt72_entry,
    hal_i386_isr_interrupt73_entry,
    hal_i386_isr_interrupt74_entry,
    hal_i386_isr_interrupt75_entry,
    hal_i386_isr_interrupt76_entry,
    hal_i386_isr_interrupt77_entry,
    hal_i386_isr_interrupt78_entry,
    hal_i386_isr_interrupt79_entry,
    hal_i386_isr_interrupt80_entry,
    hal_i386_isr_interrupt81_entry,
    hal_i386_isr_interrupt82_entry,
    hal_i386_isr_interrupt83_entry,
    hal_i386_isr_interrupt84_entry,
    hal_i386_isr_interrupt85_entry,
    hal_i386_isr_interrupt86_entry,
    hal_i386_isr_interrupt87_entry,
    hal_i386_isr_interrupt88_entry,
    hal_i386_isr_interrupt89_entry,
    hal_i386_isr_interrupt90_entry,
    hal_i386_isr_interrupt91_entry,
    hal_i386_isr_interrupt92_entry,
    hal_i386_isr_interrupt93_entry,
    hal_i386_isr_interrupt94_entry,
    hal_i386_isr_interrupt95_entry,
    hal_i386_isr_interrupt96_entry,
    hal_i386_isr_interrupt97_entry,
    hal_i386_isr_interrupt98_entry,
    hal_i386_isr_interrupt99_entry,
    hal_i386_isr_interrupt100_entry,
    hal_i386_isr_interrupt101_entry,
    hal_i386_isr_interrupt102_entry,
    hal_i386_isr_interrupt103_entry,
    hal_i386_isr_interrupt104_entry,
    hal_i386_isr_interrupt105_entry,
    hal_i386_isr_interrupt106_entry,
    hal_i386_isr_interrupt107_entry,
    hal_i386_isr_interrupt108_entry,
    hal_i386_isr_interrupt109_entry,
    hal_i386_isr_interrupt110_entry,
    hal_i386_isr_interrupt111_entry,
    hal_i386_isr_interrupt112_entry,
    hal_i386_isr_interrupt113_entry,
    hal_i386_isr_interrupt114_entry,
    hal_i386_isr_interrupt115_entry,
    hal_i386_isr_interrupt116_entry,
    hal_i386_isr_interrupt117_entry,
    hal_i386_isr_interrupt118_entry,
    hal_i386_isr_interrupt119_entry,
    hal_i386_isr_interrupt120_entry,
    hal_i386_isr_interrupt121_entry,
    hal_i386_isr_interrupt122_entry,
    hal_i386_isr_interrupt123_entry,
    hal_i386_isr_interrupt124_entry,
    hal_i386_isr_interrupt125_entry,
    hal_i386_isr_interrupt126_entry,
    hal_i386_isr_interrupt127_entry,
    hal_i386_isr_interrupt128_entry,
    hal_i386_isr_interrupt129_entry,
    hal_i386_isr_interrupt130_entry,
    hal_i386_isr_interrupt131_entry,
    hal_i386_isr_interrupt132_entry,
    hal_i386_isr_interrupt133_entry,
    hal_i386_isr_interrupt134_entry,
    hal_i386_isr_interrupt135_entry,
    hal_i386_isr_interrupt136_entry,
    hal_i386_isr_interrupt137_entry,
    hal_i386_isr_interrupt138_entry,
    hal_i386_isr_interrupt139_entry,
    hal_i386_isr_interrupt140_entry,
    hal_i386_isr_interrupt141_entry,
    hal_i386_isr_interrupt142_entry,
    hal_i386_isr_interrupt143_entry,
    hal_i386_isr_interrupt144_entry,
    hal_i386_isr_interrupt145_entry,
    hal_i386_isr_interrupt146_entry,
    hal_i386_isr_interrupt147_entry,
    hal_i386_isr_interrupt148_entry,
    hal_i386_isr_interrupt149_entry,
    hal_i386_isr_interrupt150_entry,
    hal_i386_isr_interrupt151_entry,
    hal_i386_isr_interrupt152_entry,
    hal_i386_isr_interrupt153_entry,
    hal_i386_isr_interrupt154_entry,
    hal_i386_isr_interrupt155_entry,
    hal_i386_isr_interrupt156_entry,
    hal_i386_isr_interrupt157_entry,
    hal_i386_isr_interrupt158_entry,
    hal_i386_isr_interrupt159_entry,
    hal_i386_isr_interrupt160_entry,
    hal_i386_isr_interrupt161_entry,
    hal_i386_isr_interrupt162_entry,
    hal_i386_isr_interrupt163_entry,
    hal_i386_isr_interrupt164_entry,
    hal_i386_isr_interrupt165_entry,
    hal_i386_isr_interrupt166_entry,
    hal_i386_isr_interrupt167_entry,
    hal_i386_isr_interrupt168_entry,
    hal_i386_isr_interrupt169_entry,
    hal_i386_isr_interrupt170_entry,
    hal_i386_isr_interrupt171_entry,
    hal_i386_isr_interrupt172_entry,
    hal_i386_isr_interrupt173_entry,
    hal_i386_isr_interrupt174_entry,
    hal_i386_isr_interrupt175_entry,
    hal_i386_isr_interrupt176_entry,
    hal_i386_isr_interrupt177_entry,
    hal_i386_isr_interrupt178_entry,
    hal_i386_isr_interrupt179_entry,
    hal_i386_isr_interrupt180_entry,
    hal_i386_isr_interrupt181_entry,
    hal_i386_isr_interrupt182_entry,
    hal_i386_isr_interrupt183_entry,
    hal_i386_isr_interrupt184_entry,
    hal_i386_isr_interrupt185_entry,
    hal_i386_isr_interrupt186_entry,
    hal_i386_isr_interrupt187_entry,
    hal_i386_isr_interrupt188_entry,
    hal_i386_isr_interrupt189_entry,
    hal_i386_isr_interrupt190_entry,
    hal_i386_isr_interrupt191_entry,
    hal_i386_isr_interrupt192_entry,
    hal_i386_isr_interrupt193_entry,
    hal_i386_isr_interrupt194_entry,
    hal_i386_isr_interrupt195_entry,
    hal_i386_isr_interrupt196_entry,
    hal_i386_isr_interrupt197_entry,
    hal_i386_isr_interrupt198_entry,
    hal_i386_isr_interrupt199_entry,
    hal_i386_isr_interrupt200_entry,
    hal_i386_isr_interrupt201_entry,
    hal_i386_isr_interrupt202_entry,
    hal_i386_isr_interrupt203_entry,
    hal_i386_isr_interrupt204_entry,
    hal_i386_isr_interrupt205_entry,
    hal_i386_isr_interrupt206_entry,
    hal_i386_isr_interrupt207_entry,
    hal_i386_isr_interrupt208_entry,
    hal_i386_isr_interrupt209_entry,
    hal_i386_isr_interrupt210_entry,
    hal_i386_isr_interrupt211_entry,
    hal_i386_isr_interrupt212_entry,
    hal_i386_isr_interrupt213_entry,
    hal_i386_isr_interrupt214_entry,
    hal_i386_isr_interrupt215_entry,
    hal_i386_isr_interrupt216_entry,
    hal_i386_isr_interrupt217_entry,
    hal_i386_isr_interrupt218_entry,
    hal_i386_isr_interrupt219_entry,
    hal_i386_isr_interrupt220_entry,
    hal_i386_isr_interrupt221_entry,
    hal_i386_isr_interrupt222_entry,
    hal_i386_isr_interrupt223_entry,
    hal_i386_isr_interrupt224_entry,
    hal_i386_isr_interrupt225_entry,
    hal_i386_isr_interrupt226_entry,
    hal_i386_isr_interrupt227_entry,
    hal_i386_isr_interrupt228_entry,
    hal_i386_isr_interrupt229_entry,
    hal_i386_isr_interrupt230_entry,
    hal_i386_isr_interrupt231_entry,
    hal_i386_isr_interrupt232_entry,
    hal_i386_isr_interrupt233_entry,
    hal_i386_isr_interrupt234_entry,
    hal_i386_isr_interrupt235_entry,
    hal_i386_isr_interrupt236_entry,
    hal_i386_isr_interrupt237_entry,
    hal_i386_isr_interrupt238_entry,
    hal_i386_isr_interrupt239_entry,
    hal_i386_isr_interrupt240_entry,
    hal_i386_isr_interrupt241_entry,
    hal_i386_isr_interrupt242_entry,
    hal_i386_isr_interrupt243_entry,
    hal_i386_isr_interrupt244_entry,
    hal_i386_isr_interrupt245_entry,
    hal_i386_isr_interrupt246_entry,
    hal_i386_isr_interrupt247_entry,
    hal_i386_isr_interrupt248_entry,
    hal_i386_isr_interrupt249_entry,
    hal_i386_isr_interrupt250_entry,
    hal_i386_isr_interrupt251_entry,
    hal_i386_isr_interrupt252_entry,
    hal_i386_isr_interrupt253_entry,
    hal_i386_isr_interrupt254_entry,
    hal_i386_isr_interrupt255_entry,
};

/* Interrupt Descriptor Table *************************************************/

typedef struct {
    GATE_DESCRIPTOR gates[256];
} __attribute__((aligned(4))) INTERRUPT_DESCRIPTOR_TABLE;

static void init_idt(INTERRUPT_DESCRIPTOR_TABLE *idt) {
    enum {
        KERNEL_TRAP_COUNT = sizeof(KERNEL_TRAPS) / sizeof(*KERNEL_TRAPS),
        KERNEL_INT_HANDLER_COUNT = sizeof(KERNEL_INTERRUPT_HANDLERS) / sizeof(*KERNEL_INTERRUPT_HANDLERS),
        TOTAL_HANDLER_COUNT = sizeof(idt->gates) / sizeof(*idt->gates)
    };
    tb::memory::set(idt, 0, sizeof(*idt));
    for (int i = 0; i < KERNEL_TRAP_COUNT; ++i) {
        idt->gates[i] = make_gate_descriptor((uint32_t)KERNEL_TRAPS[i], gd_flag_p | gd_flag_type_trap32 | gd_flag_dpl0);
    }
    for (int i = 0; i < KERNEL_INT_HANDLER_COUNT; ++i) {
        idt->gates[i + KERNEL_TRAP_COUNT] = make_gate_descriptor(
            (uint32_t)KERNEL_INTERRUPT_HANDLERS[i],
            gd_flag_p | gd_flag_type_int32 | ((i + KERNEL_TRAP_COUNT) == 0xa1 ? gd_flag_dpl3 : gd_flag_dpl0));
    }
}

/* IDTR ***********************************************************************/

typedef struct {
    uint16_t size;
    uint32_t offset;
} __attribute__((packed)) IDTR;

static void lidt(INTERRUPT_DESCRIPTOR_TABLE *idt, uint16_t size) {
    volatile IDTR idtr;
    idtr.offset = (uint32_t)idt;
    idtr.size = size;
    __asm__ volatile("lidt (%0)" ::"r"(&idtr));
}

/* Initialization *************************************************************/

static INTERRUPT_DESCRIPTOR_TABLE s_idt __attribute__((section(".data.ro_after_early_init")));

void krnl::hal::i386_idt_init(void) {
    init_idt(&s_idt);
}
void krnl::hal::i386_idt_load(void) {
    lidt(&s_idt, sizeof(s_idt));
}

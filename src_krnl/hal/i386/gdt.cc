/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "internal.hh"
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.hh>
#include <toolbox/base.hh>
#include <toolbox/bitmap.hh>
#include <toolbox/memory.hh>
#include <toolbox/util.hh>

/* Task state segment *********************************************************/

typedef struct {
    uint16_t link, _reserved0;
    uint32_t esp0;
    uint16_t ss0, _reserved1;
    uint32_t esp1;
    uint16_t ss1, _reserved2;
    uint32_t esp2;
    uint16_t ss2, _reserved3;
    uint32_t cr3;
    uint32_t eip;
    uint32_t eflags;
    uint32_t eax;
    uint32_t ecx;
    uint32_t edx;
    uint32_t ebx;
    uint32_t esp;
    uint32_t ebp;
    uint32_t esi;
    uint32_t edi;
    uint16_t es, _reserved4;
    uint16_t cs, _reserved5;
    uint16_t ss, _reserved6;
    uint16_t ds, _reserved7;
    uint16_t fs, _reserved8;
    uint16_t gs, _reserved9;
    uint16_t ldtr, _reserved10;
    uint16_t _reserved11, iopb;
    uint16_t ssp;
    tb::BITMAP_WORD io_bitmap[tb_bitmap_needed_word_count_(65536)];
} TASK_STATE_SEGMENT;

static void init_tss(TASK_STATE_SEGMENT *tss, void *esp0) {
    tb::memory::set(tss, 0, sizeof(*tss));
    tss->esp0 = (uint32_t)esp0;
    tss->ss0 = krnl::hal::hal_i386_gdt_kernel_ds;
    tss->iopb = sizeof(TASK_STATE_SEGMENT);
}

/* Segment descriptor (SD for short below) ************************************/

typedef struct {
    uint16_t limit_b15_to_b0, base_b15_to_b0;
    uint8_t base_b23_to_b16, access_byte, limit_b19_to_b16_and_flags, base_b31_to_b24;
} __attribute__((aligned(4))) SEGMENT_DESCRIPTOR;

/* Access byte flags */
#define SD_FLAG_ACCESS_A (1 << 0)                 /* (Normal SD) Accessed */
#define SD_FLAG_ACCESS_RW (1 << 1)                /* (Normal SD) Readable(Code)/Writable(Data) bit */
#define SD_FLAG_ACCESS_DC (1 << 2)                /* (Normal SD) Direction bit/Conforming bit - a bit hard to explain */
#define SD_FLAG_ACCESS_E (1 << 3)                 /* (Normal SD) Executable? */
#define SD_FLAG_ACCESS_TYPE_TSS16_AVL (0x1 << 0)  /* (System SD) Type = 16-bit TSS (Available) */
#define SD_FLAG_ACCESS_TYPE_LDT (0x2 << 0)        /* (System SD) Type = LDT */
#define SD_FLAG_ACCESS_TYPE_TSS16_BUSY (0x3 << 0) /* (System SD) Type = 16-bit TSS (Busy) */
#define SD_FLAG_ACCESS_TYPE_TSS32_AVL (0x9 << 0)  /* (System SD) Type = 32-bit TSS (Available) */
#define SD_FLAG_ACCESS_TYPE_TSS32_BUSY (0xb << 0) /* (System SD) Type = 32-bit TSS (Busy) */
#define SD_FLAG_ACCESS_S (1 << 4)                 /* (Both) Clear = System segment descriptor, Set = Normal */
#define SD_FLAG_ACCESS_DPL0 (0 << 5)              /* (Both) DPL=0 */
#define SD_FLAG_ACCESS_DPL1 (1 << 5)              /* (Both) DPL=1 */
#define SD_FLAG_ACCESS_DPL2 (2 << 5)              /* (Both) DPL=2 */
#define SD_FLAG_ACCESS_DPL3 (3 << 5)              /* (Both) DPL=3 */
#define SD_FLAG_ACCESS_P (1 << 7)                 /* (Both) Present? */

/* Flag byte flags */
#define SD_FLAG_L (1 << 1)  /* Long-mode(64-bit) */
#define SD_FLAG_DB (1 << 2) /* Size flag - 0=16-bit/64-bit, 1=32-bit */
#define SD_FLAG_G (1 << 3)  /* Granularity flag - 0=1-byte blocks, 1=4K-byte blocks */

static SEGMENT_DESCRIPTOR make_segment_descriptor(uint32_t base, uint32_t limit, uint8_t flags, uint8_t access_byte) {
    SEGMENT_DESCRIPTOR res;
    tb::memory::set(&res, 0, sizeof(res));
    res.limit_b15_to_b0 = limit & 0xffff;
    res.base_b15_to_b0 = base & 0xffff;
    res.base_b23_to_b16 = (base >> 16) & 0xffff;
    res.access_byte = access_byte;
    res.limit_b19_to_b16_and_flags = ((flags & 0xf) << 4) | ((limit >> 16) & 0xf);
    res.base_b31_to_b24 = (base >> 24) & 0xff;
    return res;
}

/* Global Descriptor Table ****************************************************/

typedef struct {
    SEGMENT_DESCRIPTOR null;
    SEGMENT_DESCRIPTOR kernel_code;
    SEGMENT_DESCRIPTOR kernel_data;
    SEGMENT_DESCRIPTOR user_code;
    SEGMENT_DESCRIPTOR user_data;
    SEGMENT_DESCRIPTOR tss;
} GLOBAL_DESCRIPTOR_TABLE;

#define KERNEL_CS offsetof(GLOBAL_DESCRIPTOR_TABLE, kernel_code)
#define KERNEL_DS offsetof(GLOBAL_DESCRIPTOR_TABLE, kernel_data)
#define USER_CS (offsetof(GLOBAL_DESCRIPTOR_TABLE, user_code) | 3)
#define USER_DS (offsetof(GLOBAL_DESCRIPTOR_TABLE, user_data) | 3)
#define TSS offsetof(GLOBAL_DESCRIPTOR_TABLE, tss)

static void init_gdt(GLOBAL_DESCRIPTOR_TABLE *gdt, TASK_STATE_SEGMENT *tss_base) {
    tb::memory::set(gdt, 0, sizeof(*gdt));
    gdt->kernel_code = make_segment_descriptor(
        0,
        0xfffff,
        SD_FLAG_G | SD_FLAG_DB,
        SD_FLAG_ACCESS_P | SD_FLAG_ACCESS_S | SD_FLAG_ACCESS_RW | SD_FLAG_ACCESS_DPL0 | SD_FLAG_ACCESS_E | SD_FLAG_ACCESS_A);
    gdt->kernel_data = make_segment_descriptor(
        0,
        0xfffff,
        SD_FLAG_G | SD_FLAG_DB,
        SD_FLAG_ACCESS_P | SD_FLAG_ACCESS_S | SD_FLAG_ACCESS_RW | SD_FLAG_ACCESS_DPL0 | SD_FLAG_ACCESS_A);
    gdt->user_code = make_segment_descriptor(
        0,
        0xfffff,
        SD_FLAG_G | SD_FLAG_DB,
        SD_FLAG_ACCESS_P | SD_FLAG_ACCESS_S | SD_FLAG_ACCESS_RW | SD_FLAG_ACCESS_DPL3 | SD_FLAG_ACCESS_E | SD_FLAG_ACCESS_A);
    gdt->user_data = make_segment_descriptor(
        0,
        0xfffff,
        SD_FLAG_G | SD_FLAG_DB,
        SD_FLAG_ACCESS_P | SD_FLAG_ACCESS_S | SD_FLAG_ACCESS_RW | SD_FLAG_ACCESS_DPL3 | SD_FLAG_ACCESS_A);
    gdt->tss = make_segment_descriptor(
        (uint32_t)tss_base,
        sizeof(TASK_STATE_SEGMENT) - 1,
        SD_FLAG_DB, /* TSS size is expressed as bytes, so we don't use G flag */
        SD_FLAG_ACCESS_P | SD_FLAG_ACCESS_DPL0 | SD_FLAG_ACCESS_TYPE_TSS32_AVL);
}

/* GDTR ***********************************************************************/

typedef struct {
    uint16_t size;
    uint32_t offset;
} __attribute__((packed)) GDTR;

static void lgdt(GLOBAL_DESCRIPTOR_TABLE *gdt, uint16_t size) {
    volatile GDTR gdtr;
    gdtr.offset = (uint32_t)gdt;
    gdtr.size = size;
    __asm__ volatile("lgdt (%0)" ::"r"(&gdtr));
}

/* Segment selectors **********************************************************/

extern "C" const uint16_t krnl::hal::hal_i386_gdt_kernel_cs = KERNEL_CS;
extern "C" const uint16_t krnl::hal::hal_i386_gdt_kernel_ds = KERNEL_DS;
extern "C" const uint16_t krnl::hal::hal_i386_gdt_user_cs = USER_CS;
extern "C" const uint16_t krnl::hal::hal_i386_gdt_user_ds = USER_DS;

/* Initialization *************************************************************/

static TASK_STATE_SEGMENT s_tss;
static GLOBAL_DESCRIPTOR_TABLE s_gdt;
__attribute__((aligned(16))) static uint8_t s_esp0_initial_stack[HAL_I386_ESP0_STACK_SIZE];

void krnl::hal::i386_gdt_init(void) {
    init_tss(&s_tss, &s_esp0_initial_stack[sizeof(s_esp0_initial_stack)]);
    init_gdt(&s_gdt, &s_tss);
}
void krnl::hal::i386_gdt_load(void) {
    lgdt(&s_gdt, sizeof(s_gdt));
}
void krnl::hal::i386_gdt_set_esp0(uint8_t *esp0_stack) {
    tb_assert(tb::util::is_aligned((uint32_t)esp0_stack, 16));
    uint8_t *stack_top = &esp0_stack[HAL_I386_ESP0_STACK_SIZE];
    s_tss.esp0 = (uint32_t)stack_top;
}
void krnl::hal::i386_gdt_reload_selectors(void) {
    uint32_t cs = KERNEL_CS;
    uint32_t ds = KERNEL_DS;
    uint16_t tss = TSS;

    __asm__ volatile(
        "  lea 1f, %%eax\n"
        "  push %0\n"
        "  push %%eax\n"
        "  retf\n"
        "1:\n"
        "  mov %1, %%ds\n"
        "  mov %1, %%es\n"
        "  mov %1, %%fs\n"
        "  mov %1, %%gs\n"
        "  mov %1, %%ss\n"
        "  ltr %2\n" ::"r"(cs),
        "r"(ds),
        "r"(tss)
        : "eax" /* Used as temporary storage for LEA result */
    );
}

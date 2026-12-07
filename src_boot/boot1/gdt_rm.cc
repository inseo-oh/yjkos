/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "boot1.hh"
#include <stddef.h>
#include <stdint.h>

/* Segment descriptor (SD for short below) ************************************/

struct SEGMENT_DESCRIPTOR {
    uint16_t limit_b15_to_b0, base_b15_to_b0;
    uint8_t base_b23_to_b16, access_byte, limit_b19_to_b16_and_flags, base_b31_to_b24;

    SEGMENT_DESCRIPTOR() : limit_b15_to_b0(0),
                           base_b15_to_b0(0),
                           base_b23_to_b16(0),
                           access_byte(0),
                           limit_b19_to_b16_and_flags(0),
                           base_b31_to_b24(0) {}
} __attribute__((aligned(4)));

/* Access byte flags */
static const int sd_flag_access_a = (1 << 0)                 /* (Normal SD) Accessed */;
static const int sd_flag_access_rw = (1 << 1)                /* (Normal SD) Readable(Code)/Writable(Data) bit */;
static const int sd_flag_access_dc = (1 << 2)                /* (Normal SD) Direction bit/Conforming bit - a bit hard to explain */;
static const int sd_flag_access_e = (1 << 3)                 /* (Normal SD) Executable? */;
static const int sd_flag_access_type_tss16_avl = (0x1 << 0)  /* (System SD) Type = 16-bit tss (Available) */;
static const int sd_flag_access_type_ldt = (0x2 << 0)        /* (System SD) Type = LDT */;
static const int sd_flag_access_type_tss16_busy = (0x3 << 0) /* (System SD) Type = 16-bit tss (Busy) */;
static const int sd_flag_access_type_tss32_avl = (0x9 << 0)  /* (System SD) Type = 32-bit tss (Available) */;
static const int sd_flag_access_type_tss32_busy = (0xb << 0) /* (System SD) Type = 32-bit tss (Busy) */;
static const int sd_flag_access_s = (1 << 4)                 /* (Both) Clear = System segment descriptor, Set = Normal */;
static const int sd_flag_access_dpl0 = (0 << 5)              /* (Both) DPL=0 */;
static const int sd_flag_access_dpl1 = (1 << 5)              /* (Both) DPL=1 */;
static const int sd_flag_access_dpl2 = (2 << 5)              /* (Both) DPL=2 */;
static const int sd_flag_access_dpl3 = (3 << 5)              /* (Both) DPL=3 */;
static const int sd_flag_access_p = (1 << 7)                 /* (Both) Present? */;

/* Flag byte flags */
static const int sd_flag_l = (1 << 1)  /* Long-mode(64-bit) */;
static const int sd_flag_db = (1 << 2) /* Size flag - 0=16-bit/64-bit, 1=32-bit */;
static const int sd_flag_g = (1 << 3)  /* Granularity flag - 0=1-byte blocks, 1=4K-byte blocks */;

static SEGMENT_DESCRIPTOR make_segment_descriptor(uint32_t base, uint32_t limit, uint8_t flags, uint8_t access_byte) {
    SEGMENT_DESCRIPTOR res;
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
} GLOBAL_DESCRIPTOR_TABLE;

static const size_t kernel_cs = offsetof(GLOBAL_DESCRIPTOR_TABLE, kernel_code);
static const size_t kernel_ds = offsetof(GLOBAL_DESCRIPTOR_TABLE, kernel_data);

static void init_gdt(GLOBAL_DESCRIPTOR_TABLE *gdt) {
    *gdt = GLOBAL_DESCRIPTOR_TABLE();
    gdt->kernel_code = make_segment_descriptor(
        0,
        0xfffff,
        sd_flag_g | sd_flag_db,
        sd_flag_access_p | sd_flag_access_s | sd_flag_access_rw | sd_flag_access_dpl0 | sd_flag_access_e | sd_flag_access_a);
    gdt->kernel_data = make_segment_descriptor(
        0,
        0xfffff,
        sd_flag_g | sd_flag_db,
        sd_flag_access_p | sd_flag_access_s | sd_flag_access_rw | sd_flag_access_dpl0 | sd_flag_access_a);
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

const uint16_t gdt_kernel_cs = kernel_cs;
const uint16_t gdt_kernel_ds = kernel_ds;

/* Initialization *************************************************************/

static GLOBAL_DESCRIPTOR_TABLE s_gdt;

typedef void (*BOOT1_CONSTRUCTOR)(void);

extern "C" {
extern BOOT1_CONSTRUCTOR __boot1_rm_ctors_begin__[];
extern BOOT1_CONSTRUCTOR __boot1_rm_ctors_end__[];
extern BOOT1_CONSTRUCTOR __boot1_rm_init_array_begin__[];
extern BOOT1_CONSTRUCTOR __boot1_rm_init_array_end__[];

void boot1_rm_run_constructors(void) {
    BOOT1_CONSTRUCTOR *ctor;

    /* Legacy .ctors entries are executed in reverse link order. */
    ctor = __boot1_rm_ctors_end__;
    while (ctor > __boot1_rm_ctors_begin__) {
        ctor--;
        if (*ctor != 0 && (uintptr_t)*ctor != (uintptr_t)-1) {
            (*ctor)();
        }
    }

    for (ctor = __boot1_rm_init_array_begin__; ctor < __boot1_rm_init_array_end__; ++ctor) {
        if (*ctor != 0) {
            (*ctor)();
        }
    }
}
}

void gdt_init(void) {
    init_gdt(&s_gdt);
}
void gdt_load(void) {
    lgdt((GLOBAL_DESCRIPTOR_TABLE *)((uintptr_t)&s_gdt + 0x10000), sizeof(s_gdt));
}

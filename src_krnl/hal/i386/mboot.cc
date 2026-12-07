/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <new.hh>
#include "internal.hh"
#include "sections.hh"
#include <kernel/result.hh>
#include <kernel/phys.hh>
#include <kernel/mem/pmm.hh>
#include <multiboot.h>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.hh>
#include <toolbox/base.hh>
#include <toolbox/humsize.hh>
#include <toolbox/memory.hh>

/*******************************************************************************
 * Memory map
 ******************************************************************************/

static char const *get_memory_type_name(int type) {
    switch (type) {
    case MULTIBOOT_MEMORY_AVAILABLE:
        return "AVAILABLE";
    case MULTIBOOT_MEMORY_RESERVED:
        return "RESERVED";
    case MULTIBOOT_MEMORY_ACPI_RECLAIMABLE:
        return "ACPI_RECLAIMABLE";
    case MULTIBOOT_MEMORY_NVS:
        return "NVS";
    case MULTIBOOT_MEMORY_BADRAM:
        return "BADRAM";
    }
    return "?";
}

struct MEM_REGION {
    krnl::PHYS_PTR base;
    long len;      /* in bytes */
    uint32_t type; /* See MULTIBOOT_MEMORY_~ values */

    MEM_REGION() : base(krnl::PHYS_PTR(0)), len(0), type(0) {}
    MEM_REGION(krnl::PHYS_PTR base, long len, uint32_t type) : base(base), len(len), type(type) {}
};

static bool process_mmap_entry(MEM_REGION *entry_out, multiboot_memory_map_t const *entry_in) {
    uint64_t first_addr = entry_in->addr;
    if (UINT32_MAX < first_addr) {
        tb_printf("Memory Map Warning: First address %0lx%0lx is outside of 32-bit range",
                  static_cast<unsigned long>(first_addr >> 32),
                  static_cast<unsigned long>(first_addr & 0xffffffffUL));
        return false;
    }
    uint64_t last_addr = first_addr + entry_in->len - 1;
    if (UINT64_MAX - entry_in->len < last_addr) {
        last_addr = UINT64_MAX;
    }
    if (UINT32_MAX < last_addr) {
        tb_printf("Memory Map Warning: Last address %0lx%0lx is outside of 32-bit range",
                  static_cast<unsigned long>(last_addr >> 32),
                  static_cast<unsigned long>(last_addr & 0xffffffffUL));
        last_addr = UINT32_MAX;
    }
    entry_out->base.addr = first_addr;
    entry_out->len = last_addr - first_addr + 1;
    entry_out->type = entry_in->type;
    return true;
}
static void load_mmap(MEM_REGION **entries_out, long *entries_len_out, multiboot_info_t const *info) {
    size_t mb_read_len = 0;
    uintptr_t next_mb_entry_addr = info->mmap_addr;
    size_t mb_entry_size;

    MEM_REGION *res_entries = NULL;
    long res_entries_len = 0;
    for (int entry_idx = 0; mb_read_len < info->mmap_length; entry_idx++, next_mb_entry_addr += mb_entry_size, mb_read_len += mb_entry_size) {
        /* Read length first ***************************************************/
        krnl::phys_copy_in(&mb_entry_size, (krnl::PHYS_PTR){next_mb_entry_addr}, sizeof(mb_entry_size));
        mb_entry_size += sizeof(uint32_t);
        if (mb_entry_size < sizeof(multiboot_memory_map_t)) {
            tb_printf("Memory Map entry %d Warning: Entry size %ld is smaller than minimum(%ld)\n", entry_idx, (long)mb_entry_size, (long)sizeof(multiboot_memory_map_t));
            continue;
        }
        /* Then read full entry ***********************************************/
        multiboot_memory_map_t mb_entry;
        krnl::phys_copy_in(&mb_entry, (krnl::PHYS_PTR){next_mb_entry_addr}, sizeof(mb_entry));

        /* Skip zero-length entries *******************************************/
        if (mb_entry.len == 0) {
            continue;
        }

        /* Process this entry *************************************************/
        MEM_REGION entry(0, 0, 0);
        if (!process_mmap_entry(&entry, &mb_entry)) {
            continue;
        }

        /* Create MMAP_ENTRY value ********************************************/
        MEM_REGION *new_entries = new (NOTHROW) MEM_REGION[res_entries_len + 1];
        if (new_entries == NULL) {
            /* Not enough memory */
            tb_printf("Memory Map entry %d Warning: Not enough memory to load more", entry_idx);
            break;
        }
        for (long i = 0; i < res_entries_len; i++) {
            new_entries[i] = res_entries[i];
        }
        delete[] res_entries;
        res_entries = new_entries;
        res_entries_len += 1;
        res_entries[res_entries_len - 1] = entry;
    }
    *entries_out = res_entries;
    *entries_len_out = res_entries_len;
}
static void print_mmap(MEM_REGION const *entries, long entries_len) {
    tb_printf("# Memory map\n");
    tb_printf("| From address | To address | Length | Type             |\n");
    tb_printf("+--------------+------------+--------+------------------+\n");
    for (long i = 0; i < entries_len; i++) {
        MEM_REGION const *entry = &entries[i];
        long disp_len;
        char const *disp_len_unit;
        tb::humsize::to_readable_len(&disp_len, &disp_len_unit, entry->len);
        tb_printf("|     %08lx |   %08lx |  %4ld%s | %-16s |\n",
                  (unsigned long)entry->base.addr,
                  (unsigned long)entry->base.addr + entry->len - 1,
                  disp_len, disp_len_unit,
                  get_memory_type_name(entry->type));
    }
}

/*******************************************************************************
 * Excluding & registering memory regions
 ******************************************************************************/

static void exclude_mem_region(MEM_REGION *before_out, MEM_REGION *after_out, MEM_REGION const *in, MEM_REGION const *exclude) {
    krnl::PHYS_PTR in_start = in->base;
    krnl::PHYS_PTR in_end = in_start.addr + in->len;
    krnl::PHYS_PTR excl_start = exclude->base;
    krnl::PHYS_PTR excl_end = excl_start.addr + exclude->len;
    if ((in_end.addr <= excl_start.addr) || (excl_end.addr <= in_start.addr)) {
        before_out->base = in_start;
        before_out->len = in->len;
        before_out->type = in->type;
        tb::memory::set(after_out, 0, sizeof(*after_out));
        return;
    }
    krnl::PHYS_PTR before_start = in_start;
    krnl::PHYS_PTR before_end = excl_start;
    krnl::PHYS_PTR after_start = excl_end;
    krnl::PHYS_PTR after_end = in_end;

    MEM_REGION before(0, 0, 0), after(0, 0, 0);
    if (before_start.addr < before_end.addr) {
        before.base = before_start;
        before.len = before_end.addr - before_start.addr + 1;
        before.type = in->type;
    }
    if (after_start.addr < after_end.addr) {
        after.base = after_start;
        after.len = after_end.addr - after_start.addr + 1;
        after.type = in->type;
    }
    *before_out = before;
    *after_out = after;
}
static void exclude_regions(MEM_REGION **entries_out, long *entries_len_out, MEM_REGION const *in, MEM_REGION const *regions_to_exclude, long regions_to_exclude_len) {
    /*
     * Excluding each region can result 0 or 1 additional entries.
     * So after processing one exclusion entry, the list can grow by 2x and
     * that list becomes input when processing next exclusion entry.
     * So the maximum size for resulting list would be 2^<regions_to_exclude_len>.
     */
    MEM_REGION *res_regions = new (NOTHROW) MEM_REGION[1 << regions_to_exclude_len];
    if (res_regions == NULL) {
        *entries_out = NULL;
        *entries_len_out = 0;
        return;
    }
    size_t res_regions_len = 1;
    res_regions[0] = *in;
    for (long i = 0; i < regions_to_exclude_len; i++) {
        long old_regions_len = res_regions_len;
        for (long j = 0; j < old_regions_len; j++) {
            if (res_regions[j].len == 0) {
                continue;
            }
            MEM_REGION r1(0, 0, 0), r2(0, 0, 0);
            exclude_mem_region(&r1, &r2, &res_regions[j], &regions_to_exclude[i]);

            if ((r1.len != 0) && (r2.len != 0)) {
                /* Both r1 and r2 exists -> Overwrite original region with r1, copy r2 to new region entry. */
                res_regions[j].base = r1.base;
                res_regions[j].len = r1.len;
                res_regions[res_regions_len] = r2;
                res_regions_len++;
            } else if (r1.len != 0) {
                /* Only r1 exists -> Overwrite original region with r1 */
                res_regions[j].base = r1.base;
                res_regions[j].len = r1.len;
            } else if (r2.len != 0) {
                /* Only r2 exists -> Overwrite original region with r2 */
                res_regions[j].base = r2.base;
                res_regions[j].len = r2.len;
            } else {
                /* No region */
                tb::memory::set(&res_regions[j], 0, sizeof(res_regions[j]));
            }
        }
    }
    *entries_out = res_regions;
    *entries_len_out = res_regions_len;
}
static void register_region(MEM_REGION const *in) {
    MEM_REGION region = *in;
    if ((region.base.addr % HAL_I386_MMU_PAGE_SIZE) != 0) {
        long incr = HAL_I386_MMU_PAGE_SIZE - (region.base.addr % HAL_I386_MMU_PAGE_SIZE);
        region.base.addr += incr;
        region.len -= incr;
    }
    long page_count = region.len / HAL_I386_MMU_PAGE_SIZE;
    if (page_count == 0) {
        return;
    }
    krnl::RESULT res = krnl::pmm::register_mem(region.base, page_count);
    tb_assert(res == krnl::RESULT_OK);
}
static void process_mmap(MEM_REGION const *entries, long entries_len) {
    MEM_REGION regions_to_exclude[] = {
        MEM_REGION(0, 0x10000, 0),
        MEM_REGION((uint32_t)HAL_I386__KERNEL_PHYSICAL_ADDR_BEGIN, (long)((uint32_t)HAL_I386__KERNEL_PHYSICAL_ADDR_END - (uint32_t)HAL_I386__KERNEL_PHYSICAL_ADDR_BEGIN), 0),
    };
    for (long i = 0; i < entries_len; i++) {
        MEM_REGION const *entry = &entries[i];
        if (entry->type != MULTIBOOT_MEMORY_AVAILABLE) {
            continue;
        }
        MEM_REGION *excluded_entries;
        long excluded_entries_len;
        exclude_regions(
            &excluded_entries, &excluded_entries_len, entry,
            regions_to_exclude, sizeof(regions_to_exclude) / sizeof(*regions_to_exclude));
        for (long j = 0; j < excluded_entries_len; j++) {
            register_region(&entries[i]);
        }
        delete[] excluded_entries;
    }
}

/*******************************************************************************
 * Parser entrypoint
 ******************************************************************************/

void krnl::hal::i386_multiboot_parse(krnl::PHYS_PTR mb_info_addr) {
    multiboot_info_t info;
    krnl::phys_copy_in(&info, mb_info_addr, sizeof(info));
    if (info.flags & MULTIBOOT_INFO_MEM_MAP) {
        MEM_REGION *mmap;
        long mmap_len;
        load_mmap(&mmap, &mmap_len, &info);
        print_mmap(mmap, mmap_len);
        process_mmap(mmap, mmap_len);
        delete[] mmap;
    } else {
        tb_printf("Warning: No Memory Map from bootloader. No memory will be registered.\n");
    }
}

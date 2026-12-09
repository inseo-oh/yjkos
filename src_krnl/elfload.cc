/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <elf.h>
#include <kernel/elfload.hh>
#include <kernel/hal.hh>
#include <kernel/mem/vmm.hh>
#include <kernel/mem/vmmflag.hh>
#include <kernel/result.hh>
#include <new.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.hh>
#include <toolbox/base.hh>
extern "C" {
#include <elf/elf.h>
}

struct ALLOC_RANGE {
    uintptr_t start_page;
    uintptr_t end_page;
    krnl::VMM_MAP_FLAGS flags;
};

krnl::RESULT krnl::elfload(void **entrypoint_out, void const *program, long program_len, krnl::VMM_ADDRSPACE *addrspace) {
    RESULT res = krnl::RESULT_OK;
    elf_t elf;
    if (elf_newFile(program, program_len, &elf) < 0) {
        return krnl::RESULT_ERR_INVALID_EXECUTABLE;
    }

    *entrypoint_out = (void *)elf_getEntryPoint(&elf);
    long needed_range_len = 0;
    for (size_t i = 0; i < elf_getNumProgramHeaders(&elf); i++) {
        uint32_t p_type = elf_getProgramHeaderType(&elf, i);
        uint32_t p_memsz = elf_getProgramHeaderMemorySize(&elf, i);
        uint32_t p_filesz = elf_getProgramHeaderFileSize(&elf, i);
        if (p_type != PT_LOAD || p_memsz == 0) {
            continue;
        }
        if (p_memsz < p_filesz) {
            return krnl::RESULT_ERR_INVALID_EXECUTABLE;
        }
        needed_range_len++;
    }

    /* Allocate maximum amount of memory we might need ************************/
    ALLOC_RANGE *alloc_ranges = new (NOTHROW) ALLOC_RANGE[needed_range_len];
    uintptr_t *memory_boundaries = new (NOTHROW) uintptr_t[needed_range_len * 2];
    ALLOC_RANGE *merged_ranges = new (NOTHROW) ALLOC_RANGE[needed_range_len];
    krnl::VMM_OBJECT **objects = new (NOTHROW) krnl::VMM_OBJECT *[needed_range_len];
    uint32_t *map_flags = new (NOTHROW) uint32_t[needed_range_len];

    if (alloc_ranges == NULL ||
        memory_boundaries == NULL ||
        merged_ranges == NULL ||
        objects == NULL ||
        map_flags == NULL) {
        delete[] alloc_ranges;
        delete[] memory_boundaries;
        delete[] merged_ranges;
        delete[] objects;
        delete[] map_flags;
        return krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
    }

    /* Collect PT_LOAD segments ***********************************************/
    long dest_idx = 0;
    for (size_t i = 0; i < elf_getNumProgramHeaders(&elf); i++) {
        uint32_t p_type = elf_getProgramHeaderType(&elf, i);
        uint32_t p_memsz = elf_getProgramHeaderMemorySize(&elf, i);
        uint32_t p_filesz = elf_getProgramHeaderFileSize(&elf, i);
        uint32_t p_flags = elf_getProgramHeaderFlags(&elf, i);
        uintptr_t p_vaddr = elf_getProgramHeaderVaddr(&elf, i);
        if (p_type != PT_LOAD || p_memsz == 0) {
            continue;
        }
        tb_assert(p_filesz <= p_memsz);
        uintptr_t start_addr = p_vaddr;
        uintptr_t end_addr = p_vaddr + p_memsz;
        uintptr_t start_page = start_addr / krnl::hal::mmu_page_size;
        uintptr_t end_page = (end_addr / krnl::hal::mmu_page_size) + (end_addr % krnl::hal::mmu_page_size != 0);
        krnl::VMM_MAP_FLAGS flags = krnl::VMM_MAP_FLAG_NONE;
        if (p_flags & PF_W) {
            flags |= krnl::VMM_MAP_FLAG_WRITE;
        }
        alloc_ranges[dest_idx].start_page = start_page;
        alloc_ranges[dest_idx].end_page = end_page;
        alloc_ranges[dest_idx].flags = flags;
        dest_idx++;
    }

    /* Collect memory boundaries **********************************************/
    for (long i = 0; i < needed_range_len; i++) {
        memory_boundaries[i * 2] = alloc_ranges[i].start_page;
        memory_boundaries[i * 2 + 1] = alloc_ranges[i].end_page;
    }
    /* Sort by addresses */
    long memory_boundaries_len = needed_range_len * 2;
    for (long i = 1; i < memory_boundaries_len; i++) {
        uintptr_t value = memory_boundaries[i];
        long j = i;
        while (0 < j && value < memory_boundaries[j - 1]) {
            memory_boundaries[j] = memory_boundaries[j - 1];
            j--;
        }
        memory_boundaries[j] = value;
    }
    /* Deduplicate list */
    long unique_count = 0;
    for (long i = 0; i < memory_boundaries_len; i++) {
        if (unique_count == 0 || memory_boundaries[i] != memory_boundaries[unique_count - 1]) {
            memory_boundaries[unique_count++] = memory_boundaries[i];
        }
    }
    memory_boundaries_len = unique_count;

    /* Merge regions **********************************************************/
    long merged_ranges_len = 0;
    for (long i = 0; i < memory_boundaries_len - 1; i++) {
        uintptr_t start = memory_boundaries[i];
        uintptr_t end = memory_boundaries[i + 1];

        krnl::VMM_MAP_FLAGS flags = krnl::VMM_MAP_FLAG_NONE;
        bool covered = false;
        for (long j = 0; j < needed_range_len; j++) {
            ALLOC_RANGE const *entry = &alloc_ranges[j];
            if (entry->start_page <= start && end <= entry->end_page) {
                covered = true;
                flags |= entry->flags;
            }
        }
        if (!covered) {
            continue;
        }
        // If the range is contiguous AND have same permission, merge two ranges.
        if (0 < merged_ranges_len) {
            ALLOC_RANGE *last = &merged_ranges[merged_ranges_len - 1];
            if (last->end_page == start && last->flags == flags) {
                last->end_page = end;
                continue;
            }
        }
        merged_ranges[merged_ranges_len].start_page = start;
        merged_ranges[merged_ranges_len].end_page = end;
        merged_ranges[merged_ranges_len].flags = flags;
        merged_ranges_len++;
    }

    /* Allocate VM objects *****************************************************/
    for (long i = 0; i < merged_ranges_len; i++) {
        ALLOC_RANGE const *entry = &merged_ranges[i];
        uintptr_t address = entry->start_page * krnl::hal::mmu_page_size;
        long alloc_size = (entry->end_page - entry->start_page) * krnl::hal::mmu_page_size;
        res = krnl::vmm::alloc_at(
            &objects[i],
            addrspace,
            (void *)address,
            alloc_size,
            entry->flags | krnl::VMM_MAP_FLAG_WRITE /* Temporaily force-enable writes(For loading the program) */
        );
        map_flags[i] = entry->flags;
        if (res != krnl::RESULT_OK) {
            for (long j = 0; j < i; j++) {
                krnl::vmm::free(objects[j]);
            }
            res = krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
            goto out;
        }
    }

    /* Now we finally load program ********************************************/
    {
        enter_critical_section();
        krnl::VMM_ADDRSPACE *old_addrspace = krnl::vmm::current_user_addrspace();
        krnl::vmm::switch_to_user_addrspace(addrspace);
        elf_loadFile(&elf, VIRTUAL);
        /* Protect pages as needed */
        for (long i = 0; i < merged_ranges_len; i++) {
            krnl::VMM_OBJECT *object = objects[i];
            krnl::VMM_MAP_FLAGS flags = static_cast<krnl::VMM_MAP_FLAGS>(map_flags[i]);
            krnl::hal::mmu_remap(object->base, object->size / krnl::hal::mmu_page_size, flags | (addrspace->is_user ? krnl::VMM_MAP_FLAG_USER : krnl::VMM_MAP_FLAG_NONE));
        }
        if (old_addrspace != NULL) {
            krnl::vmm::switch_to_user_addrspace(old_addrspace);
        }
        leave_critical_section();
    }

    res = krnl::RESULT_OK;
out:
    /* TODO: Store some of these somewhere, and perform shrink-to-fit to save memory */
    delete[] alloc_ranges;
    delete[] memory_boundaries;
    delete[] merged_ranges;
    delete[] objects;
    delete[] map_flags;
    return res;
}

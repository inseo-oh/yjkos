// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include <kernel/elfload.h>
#include <kernel/hal.h>
#include <kernel/mem/vmm.h>
#include <kernel/mem/vmm.h>
#include <kernel/result.h>
#include <toolbox/heap.h>
#include <toolbox/heap.h>
#include <string.h>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.h>
#include <toolbox/base.h>
#include <elf/elf.h>

typedef struct ALLOC_RANGE {
    uintptr_t start_page;
    uintptr_t end_page;
    VMM_MAP_FLAGS flags;
} ALLOC_RANGE;

RESULT elfload(void **entrypoint_out, void const *program, long program_len, VMM_ADDRSPACE *addrspace) {
    RESULT res = RESULT_OK;
    if (entrypoint_out == NULL || program == NULL || addrspace == NULL) {
        return RESULT_ERR_ILLEGAL_PTR;
    }
    if (program_len <= 0) {
        return RESULT_ERR_INVALID_EXECUTABLE;
    }

    elf_t elf;
    if (elf_newFile(program, program_len, &elf) < 0) {
        return RESULT_ERR_INVALID_EXECUTABLE;
    }
    if (elf.elfClass != ELFCLASS32) {
        return RESULT_ERR_INVALID_EXECUTABLE;
    }

    Elf32_Ehdr const *header = (Elf32_Ehdr const *)(program);
    if (header->e_ident[EI_DATA] != ELFDATA2LSB ||
        header->e_ident[EI_VERSION] != EV_CURRENT ||
        header->e_type != ET_EXEC ||
        header->e_machine != EM_386 ||
        header->e_version != EV_CURRENT) {
        return RESULT_ERR_INVALID_EXECUTABLE;
    }

    uintptr_t program_addr = (uintptr_t)program;
    if ((uintptr_t)program_len > UINTPTR_MAX - program_addr) {
        return RESULT_ERR_INVALID_EXECUTABLE;
    }

    uintptr_t entrypoint = elf_getEntryPoint(&elf);
    uintptr_t addrspace_start;
    uintptr_t addrspace_end;
    if (addrspace->is_user) {
        addrspace_start = 0x80000000;
        addrspace_end = (uintptr_t)hal_mmu_kernel_space_base();
    } else {
        addrspace_start = (uintptr_t)hal_mmu_kernel_vm_start();
        addrspace_end = (uintptr_t)hal_mmu_kernel_vm_end() + 1;
    }
    bool entrypoint_is_executable = false;
    long needed_range_len = 0;
    for (size_t i = 0; i < elf_getNumProgramHeaders(&elf); i++) {
        uint32_t p_type = elf_getProgramHeaderType(&elf, i);
        uint32_t p_memsz = elf_getProgramHeaderMemorySize(&elf, i);
        uint32_t p_filesz = elf_getProgramHeaderFileSize(&elf, i);
        size_t p_offset = elf_getProgramHeaderOffset(&elf, i);
        if (p_type == PT_INTERP || p_type == PT_DYNAMIC || p_type == PT_TLS) {
            return RESULT_ERR_INVALID_EXECUTABLE;
        }
        if (p_type != PT_LOAD) {
            continue;
        }
        if (p_memsz < p_filesz || p_offset > (size_t)program_len || p_filesz > (size_t)program_len - p_offset) {
            return RESULT_ERR_INVALID_EXECUTABLE;
        }
        if (p_memsz == 0) {
            continue;
        }

        uintptr_t p_vaddr = elf_getProgramHeaderVaddr(&elf, i);
        if (p_memsz > UINTPTR_MAX - p_vaddr) {
            return RESULT_ERR_INVALID_EXECUTABLE;
        }
        uintptr_t seg_end_addr = p_vaddr + p_memsz;
        if (p_vaddr < addrspace_start || seg_end_addr > addrspace_end) {
            return RESULT_ERR_INVALID_EXECUTABLE;
        }
        if ((elf_getProgramHeaderFlags(&elf, i) & PF_X) != 0 && p_vaddr <= entrypoint && entrypoint < seg_end_addr) {
            entrypoint_is_executable = true;
        }
        needed_range_len++;
    }
    if (needed_range_len == 0 || !entrypoint_is_executable) {
        return RESULT_ERR_INVALID_EXECUTABLE;
    }

    // Allocate maximum amount of memory we might need =========================
    ALLOC_RANGE *alloc_ranges = heap_malloc(sizeof(ALLOC_RANGE) * (size_t)(needed_range_len));
    uintptr_t *mem_boundaries = heap_malloc(sizeof(uintptr_t) * (size_t)(needed_range_len * 2));
    ALLOC_RANGE *merged_ranges = heap_malloc(sizeof(ALLOC_RANGE) * (size_t)(needed_range_len));
    VMM_OBJ **objs = heap_malloc(sizeof(VMM_OBJ *) * (size_t)(needed_range_len));
    uint32_t *map_flags = heap_malloc(sizeof(uint32_t) * (size_t)(needed_range_len));

    if (alloc_ranges == NULL ||
        mem_boundaries == NULL ||
        merged_ranges == NULL ||
        objs == NULL ||
        map_flags == NULL) {
        heap_free(alloc_ranges);
        heap_free(mem_boundaries);
        heap_free(merged_ranges);
        heap_free(objs);
        heap_free(map_flags);
        return RESULT_ERR_NOT_ENOUGH_MEM;
    }

    // Collect PT_LOAD segments ============================================*===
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
        assert(p_filesz <= p_memsz);
        uintptr_t seg_start_addr = p_vaddr;
        uintptr_t seg_end_addr = p_vaddr + p_memsz;
        uintptr_t start_page = seg_start_addr / hal_mmu_page_size;
        uintptr_t end_page = (seg_end_addr / hal_mmu_page_size) + (seg_end_addr % hal_mmu_page_size != 0);
        VMM_MAP_FLAGS flags = VMM_MAP_FLAG_NONE;
        if (p_flags & PF_W) {
            flags |= VMM_MAP_FLAG_WRITE;
        }
        alloc_ranges[dest_idx].start_page = start_page;
        alloc_ranges[dest_idx].end_page = end_page;
        alloc_ranges[dest_idx].flags = flags;
        dest_idx++;
    }

    // Collect memory boundaries ===============================================
    for (long i = 0; i < needed_range_len; i++) {
        mem_boundaries[i * 2] = alloc_ranges[i].start_page;
        mem_boundaries[i * 2 + 1] = alloc_ranges[i].end_page;
    }
    // Sort by addresses
    long mem_boundaries_len = needed_range_len * 2;
    for (long i = 1; i < mem_boundaries_len; i++) {
        uintptr_t value = mem_boundaries[i];
        long j = i;
        while (0 < j && value < mem_boundaries[j - 1]) {
            mem_boundaries[j] = mem_boundaries[j - 1];
            j--;
        }
        mem_boundaries[j] = value;
    }
    // Deduplicate list
    long unique_count = 0;
    for (long i = 0; i < mem_boundaries_len; i++) {
        if (unique_count == 0 || mem_boundaries[i] != mem_boundaries[unique_count - 1]) {
            mem_boundaries[unique_count++] = mem_boundaries[i];
        }
    }
    mem_boundaries_len = unique_count;

    // Merge regions ===========================================================
    long merged_ranges_len = 0;
    for (long i = 0; i < mem_boundaries_len - 1; i++) {
        uintptr_t start = mem_boundaries[i];
        uintptr_t end = mem_boundaries[i + 1];

        VMM_MAP_FLAGS flags = VMM_MAP_FLAG_NONE;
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

    // Allocate VM objects ======================================================
    for (long i = 0; i < merged_ranges_len; i++) {
        ALLOC_RANGE const *entry = &merged_ranges[i];
        uintptr_t addr = entry->start_page * hal_mmu_page_size;
        long alloc_size = (entry->end_page - entry->start_page) * hal_mmu_page_size;
        res = vmm_addrspace_alloc_at(addrspace,
            &objs[i],
            (void *)addr,
            alloc_size,
            entry->flags | VMM_MAP_FLAG_WRITE // Temporaily force-enable writes(For loading the program)
        );
        map_flags[i] = entry->flags;
        if (res != RESULT_OK) {
            for (long j = 0; j < i; j++) {
                vmm_obj_release(objs[j]);
            }
            goto out;
        }
    }

    // Now we finally load program =============================================
    {
        enter_critical_section();
        VMM_ADDRSPACE *old_addrspace = vmm_current_user_addrspace();
        vmm_switch_to_user_addrspace(addrspace);
        for (size_t i = 0; i < elf_getNumProgramHeaders(&elf); i++) {
            uint32_t p_type = elf_getProgramHeaderType(&elf, i);
            uint32_t p_memsz = elf_getProgramHeaderMemorySize(&elf, i);
            if (p_type != PT_LOAD || p_memsz == 0) {
                continue;
            }
            uintptr_t dest = elf_getProgramHeaderVaddr(&elf, i);
            size_t len = elf_getProgramHeaderFileSize(&elf, i);
            uintptr_t src = (uintptr_t)elf.elfFile + elf_getProgramHeaderOffset(&elf, i);
            memcpy((void *)dest, (void *)src, len);
            dest += len;
            memset((void *)dest, 0, elf_getProgramHeaderMemorySize(&elf, i) - len);
        }
        // Protect pages as needed
        for (long i = 0; i < merged_ranges_len; i++) {
            VMM_OBJ *obj = objs[i];
            VMM_MAP_FLAGS flags = (VMM_MAP_FLAGS)(map_flags[i]);
            hal_mmu_remap(obj->virt_base, obj->size_bytes / hal_mmu_page_size, flags | (addrspace->is_user ? VMM_MAP_FLAG_USER : VMM_MAP_FLAG_NONE));
        }
        if (old_addrspace != NULL) {
            vmm_switch_to_user_addrspace(old_addrspace);
        }
        leave_critical_section();
    }

    *entrypoint_out = (void *)entrypoint;
    res = RESULT_OK;
out:
    // TODO: Store some of these somewhere, and perform shrink-to-fit to save memory
    heap_free(alloc_ranges);
    heap_free(mem_boundaries);
    heap_free(merged_ranges);
    heap_free(objs);
    heap_free(map_flags);
    return res;
}

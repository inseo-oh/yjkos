// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include "hal/i386/internal.h"
#include "hal/i386/sections.h"
#include <kernel/core.h>
#include <kernel/elfload.h>
#include <kernel/hal.h>
#include <kernel/handles.h>
#include <kernel/mem/pmm.h>
#include <kernel/mem/vmm.h>
#include <kernel/phys.h>
#include <kernel/result.h>
#include <kernel/syscall.h>
#include <kernel/tasks/process.h>
#include <kernel/tasks/sched.h>
#include <kernel/tasks/thread.h>
#include <kernel/traps.h>
#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/base.h>
#include <toolbox/heap.h>
#include <toolbox/util.h>

static bool is_valid_vmm_alloc_args(uint32_t size, PHYS_PTR phys_base, uint32_t flags) {
    uint32_t valid_flags = VMM_MAP_FLAG_WRITE | VMM_MAP_FLAG_USER;
    long max_size = LONG_MAX - (hal_mmu_page_size - 1);
    uintptr_t rounded_size = ((uintptr_t)size + hal_mmu_page_size - 1) & ~((uintptr_t)hal_mmu_page_size - 1);
    bool has_valid_phys_base = phys_base.phys_addr == VMM_OBJ_NO_PHYS.phys_addr || phys_base.phys_addr % hal_mmu_page_size == 0;
    bool phys_range_fits = phys_base.phys_addr == VMM_OBJ_NO_PHYS.phys_addr || (rounded_size != 0 && rounded_size <= UINTPTR_MAX - phys_base.phys_addr);
    return size != 0 && size <= (uint32_t)max_size && has_valid_phys_base && phys_range_fits && (flags & ~valid_flags) == 0;
}
static bool vmm_addr_range_overflows(void *virt_base, uint32_t size) {
    uintptr_t rounded_size = ((uintptr_t)size + hal_mmu_page_size - 1) & ~((uintptr_t)hal_mmu_page_size - 1);
    return rounded_size == 0 || rounded_size > UINTPTR_MAX - (uintptr_t)virt_base;
}
static bool is_allowed_user_phys_mapping(PHYS_PTR phys_base, uint32_t size) {
    if (phys_base.phys_addr == VMM_OBJ_NO_PHYS.phys_addr) {
        return true;
    }

    uintptr_t rounded_size = ((uintptr_t)size + hal_mmu_page_size - 1) & ~((uintptr_t)hal_mmu_page_size - 1);
    uintptr_t range_end = phys_base.phys_addr + rounded_size;
    uintptr_t kernel_start = (uintptr_t)KERNEL_PHYS_BEGIN;
    uintptr_t kernel_end = (uintptr_t)KERNEL_PHYS_END;
    if (phys_base.phys_addr < kernel_end && kernel_start < range_end) {
        return false;
    }
    uintptr_t io_start = 0x000a0000;
    uintptr_t io_end = 0x00100000;
    if (phys_base.phys_addr < 0x00100000) {
        return io_start <= phys_base.phys_addr && range_end <= io_end;
    }

    // Other device apertures lie outside the RAM ranges owned by the PMM.
    return !pmm_overlaps_registered_phys_range(phys_base, (long)rounded_size);
}

typedef uint32_t(SYSCALL_HANDLER)(uint32_t args[SYSCALL_MAX_ARG_COUNT]);

static uint32_t syscall_write_char(uint32_t args[SYSCALL_MAX_ARG_COUNT]) {
    printf("\x1b[36m%c\x1b[0m", (char)args[0]);
    return RESULT_OK;
}
static uint32_t syscall_write_chars(uint32_t args[SYSCALL_MAX_ARG_COUNT]) {
    uint32_t packed_chars = args[0];
    uint32_t count = args[1];
    if (count > 4) {
        count = 4;
    }
    printf("\x1b[36m");
    for (uint32_t i = 0; i < count; i++) {
        hal_console_write((char)(packed_chars >> (i * 8)));
    }
    printf("\x1b[0m");
    return RESULT_OK;
}
static uint32_t syscall_vmm_alloc_obj(uint32_t args[SYSCALL_MAX_ARG_COUNT]) {
    VMM_ADDRSPACE *addrspace = vmm_current_user_addrspace();
    PHYS_PTR phys_base = (PHYS_PTR){.phys_addr = args[0]};
    uint32_t size = args[1];
    uint32_t flags = args[2];
    VMM_OBJ *obj = NULL;
    RESULT res;
    if (!is_valid_vmm_alloc_args(size, phys_base, flags)) {
        res = RESULT_ERR_INVALID_ARG;
    } else if (addrspace == NULL) {
        res = RESULT_ERR_ACCESS_VIOLATION;
    } else if (!is_allowed_user_phys_mapping(phys_base, size)) {
        res = RESULT_ERR_ACCESS_VIOLATION;
    } else {
        res = vmm_addrspace_alloc_obj(addrspace, &obj, phys_base, (long)size, (VMM_MAP_FLAGS)(flags));
    }
    if (res == RESULT_OK) {
        return (uint32_t)obj->virt_base;
    }
    if (obj != NULL) {
        vmm_obj_release(obj);
    }
    return res;
}
static uint32_t syscall_vmm_alloc_obj_at(uint32_t args[SYSCALL_MAX_ARG_COUNT]) {
    VMM_ADDRSPACE *addrspace = vmm_current_user_addrspace();
    void *virt_base = (void *)args[0];
    PHYS_PTR phys_base = (PHYS_PTR){.phys_addr = args[1]};
    uint32_t size = args[2];
    uint32_t flags = args[3];
    VMM_OBJ *obj = NULL;
    RESULT res;
    if (!is_valid_vmm_alloc_args(size, phys_base, flags) || (uintptr_t)virt_base % hal_mmu_page_size != 0 || vmm_addr_range_overflows(virt_base, size)) {
        res = RESULT_ERR_INVALID_ARG;
    } else if (addrspace == NULL) {
        res = RESULT_ERR_ACCESS_VIOLATION;
    } else if (!is_allowed_user_phys_mapping(phys_base, size)) {
        res = RESULT_ERR_ACCESS_VIOLATION;
    } else {
        res = vmm_addrspace_alloc_obj_at(addrspace, &obj, virt_base, phys_base, (long)size, (VMM_MAP_FLAGS)(flags));
    }
    if (res == RESULT_OK) {
        return (uint32_t)obj->virt_base;
    }
    if (obj != NULL) {
        vmm_obj_release(obj);
    }
    return res;
}
static uint32_t syscall_vmm_free(uint32_t args[SYSCALL_MAX_ARG_COUNT]) {
    VMM_ADDRSPACE *addrspace = vmm_current_user_addrspace();
    void *obj_base = (void *)args[0];
    VMM_OBJ *found_obj = NULL;
    for (long i = 0; i < addrspace->allocated_objs.len; i++) {
        VMM_OBJ *obj = addrspace->allocated_objs.data[i];
        if (obj->virt_base == obj_base) {
            found_obj = obj;
            break;
        }
    }
    if (found_obj != NULL) {
        vmm_obj_release(found_obj);
    } else {
        printf("syscall: SYSCALL_VMM_FREE: %p does not match any VM object\n", obj_base);
    }
    return RESULT_OK;
}
static uint32_t syscall_io_out8(uint32_t args[SYSCALL_MAX_ARG_COUNT]) {
    hal_io_out8(args[0], args[1]);
    return RESULT_OK;
}
static uint32_t syscall_io_out16(uint32_t args[SYSCALL_MAX_ARG_COUNT]) {
    hal_io_out16(args[0], args[1]);
    return RESULT_OK;
}
static uint32_t syscall_io_out32(uint32_t args[SYSCALL_MAX_ARG_COUNT]) {
    hal_io_out32(args[0], args[1]);
    return RESULT_OK;
}
static uint32_t syscall_io_in8(uint32_t args[SYSCALL_MAX_ARG_COUNT]) {
    return hal_io_in8(args[0]);
}
static uint32_t syscall_io_in16(uint32_t args[SYSCALL_MAX_ARG_COUNT]) {
    return hal_io_in16(args[0]);
}
static uint32_t syscall_io_in16_rep(uint32_t args[SYSCALL_MAX_ARG_COUNT]) {
    hal_io_in16_rep(args[0], (void *)args[1], args[2]);
    return RESULT_OK;
}
static uint32_t syscall_io_in32(uint32_t args[SYSCALL_MAX_ARG_COUNT]) {
    return hal_io_in32(args[0]);
}
static uint32_t syscall_get_uptime_ms(uint32_t args[SYSCALL_MAX_ARG_COUNT]) {
    (void)args;
    return get_uptime_ms();
}
static uint32_t syscall_pic_poll_irq(uint32_t args[SYSCALL_MAX_ARG_COUNT]) {
    return hal_pic_poll_irq(args[0]);
}
static uint32_t syscall_pic_unmask_irq(uint32_t args[SYSCALL_MAX_ARG_COUNT]) {
    uint32_t irq_num = args[0];
    RESULT res = RESULT_OK;
    if (irq_num >= 16) {
        res = RESULT_ERR_INVALID_ARG;
    } else {
        hal_i386_pic_unmask_irq(irq_num);
    }
    return res;
}
static uint32_t syscall_load_program(uint32_t args[SYSCALL_MAX_ARG_COUNT]) {
    RESULT res;
    PROCESS *user_proc = NULL;
    THREAD *user_thrd = NULL;
    VMM_ADDRSPACE *kernel_addrspace = NULL;
    VMM_OBJ **prog_alias_pages = NULL;
    void *prog_alias_base = NULL;
    void *entrypoint = NULL;
    void *prog = NULL;
    long prog_len = args[1];
    long prog_page_count = 0;
    uintptr_t prog_addr = args[0];
    uintptr_t kernel_space_base = (uintptr_t)hal_mmu_kernel_space_base();
    uintptr_t prog_offset = 0;
    if (prog_len <= 0 || prog_addr >= kernel_space_base || (uintptr_t)prog_len > kernel_space_base - prog_addr) {
        res = RESULT_ERR_ILLEGAL_PTR;
        goto out;
    }
    prog_offset = prog_addr % hal_mmu_page_size;
    if ((uintptr_t)prog_len > (uintptr_t)LONG_MAX - prog_offset - (hal_mmu_page_size - 1)) {
        res = RESULT_ERR_INVALID_ARG;
        goto out;
    }
    prog_page_count = (prog_offset + prog_len + hal_mmu_page_size - 1) / hal_mmu_page_size;
    prog_alias_pages = heap_malloc(sizeof(*prog_alias_pages) * (size_t)prog_page_count);
    if (prog_alias_pages == NULL) {
        res = RESULT_ERR_NOT_ENOUGH_MEM;
        goto out;
    }
    for (long i = 0; i < prog_page_count; i++) {
        prog_alias_pages[i] = NULL;
    }
    kernel_addrspace = vmm_kernel_addrspace();
    // We can't do single map_unaligned(), because the physical range may not be contiguous.
    res = RESULT_OK;
    {
        enter_critical_section();
        long mapped_len = 0;
        for (long i = 0; i < prog_page_count; i++) {
            PHYS_PTR phys_page = {.phys_addr = 0};
            void *src = (void *)(prog_addr + mapped_len);
            res = hal_mmu_check_access_and_translate(&phys_page, src, VMM_MAP_FLAG_USER);
            if (res != RESULT_OK) {
                res = RESULT_ERR_ILLEGAL_PTR;
                break;
            }
            long map_len = hal_mmu_page_size - (phys_page.phys_addr % hal_mmu_page_size);
            if (map_len > prog_len - mapped_len) {
                map_len = prog_len - mapped_len;
            }
            void *mapped = vmm_addrspace_map_unaligned(kernel_addrspace, &prog_alias_pages[i], phys_page, map_len, VMM_MAP_FLAG_NONE);
            if (mapped == NULL) {
                res = RESULT_ERR_NOT_ENOUGH_MEM;
                break;
            }
            if (i == 0) {
                prog_alias_base = mapped;
            } else if ((uintptr_t)mapped != (uintptr_t)prog_alias_base + mapped_len) {
                vmm_obj_release(prog_alias_pages[i]);
                prog_alias_pages[i] = NULL;
                res = RESULT_ERR_NOT_ENOUGH_MEM;
                break;
            }
            mapped_len += map_len;
        }
        leave_critical_section();
    }
    if (res != RESULT_OK) {
        goto out;
    }
    res = process_create(&user_proc, true);
    if (res != RESULT_OK) {
        goto out;
    }
    prog = prog_alias_base;
    res = elfload(&entrypoint, prog, prog_len, user_proc->addrspace);
    if (res != RESULT_OK) {
        goto out;
    }
    res = thread_create(&user_thrd, user_proc, 1024 * 1024, (void (*)(void *))(uintptr_t)entrypoint, NULL);
    if (res != RESULT_OK) {
        goto out;
    }
    sched_enqueue_thread(user_thrd);
    res = RESULT_OK;
out:
    if (prog_alias_pages != NULL) {
        for (long i = 0; i < prog_page_count; i++) {
            if (prog_alias_pages[i] != NULL) {
                vmm_obj_release(prog_alias_pages[i]);
            }
        }
    }
    heap_free(prog_alias_pages);
    if (user_proc != NULL) {
        process_release_ref(user_proc);
    }
    return res;
}

static SYSCALL_HANDLER *s_syscall_table[] = {
    [SYSCALL_WRITE_CHAR] = syscall_write_char,
    [SYSCALL_WRITE_CHARS] = syscall_write_chars,
    [SYSCALL_VMM_ALLOC_OBJ] = syscall_vmm_alloc_obj,
    [SYSCALL_VMM_ALLOC_OBJ_AT] = syscall_vmm_alloc_obj_at,
    [SYSCALL_VMM_FREE] = syscall_vmm_free,
    [SYSCALL_IO_OUT8] = syscall_io_out8,
    [SYSCALL_IO_OUT16] = syscall_io_out16,
    [SYSCALL_IO_OUT32] = syscall_io_out32,
    [SYSCALL_IO_IN8] = syscall_io_in8,
    [SYSCALL_IO_IN16] = syscall_io_in16,
    [SYSCALL_IO_IN16_REP] = syscall_io_in16_rep,
    [SYSCALL_IO_IN32] = syscall_io_in32,
    [SYSCALL_GET_UPTIME_MS] = syscall_get_uptime_ms,
    [SYSCALL_PIC_POLL_IRQ] = syscall_pic_poll_irq,
    [SYSCALL_PIC_UNMASK_IRQ] = syscall_pic_unmask_irq,
    [SYSCALL_LOAD_PROGRAM] = syscall_load_program,
};

static void trap_handler(int trap_num, HAL_TRAP_FRAME *frame) {
    (void)trap_num;
    SYSCALL_INPUT input;
    hal_syscall_unpack_input(&input, frame);
    if (sizeof(s_syscall_table) / sizeof(*s_syscall_table) <= input.syscall_num) {
        hal_syscall_prepare_return(frame, RESULT_ERR_INVALID_SYSCALL);
        return;
    }
    if (s_syscall_table[input.syscall_num] == NULL) {
        hal_syscall_prepare_return(frame, RESULT_ERR_INVALID_SYSCALL);
        return;
    }
    uint32_t ret_val = s_syscall_table[input.syscall_num](input.args);
    hal_syscall_prepare_return(frame, ret_val);
}

void syscall_init(void) {
    traps_register_handler(HAL_SYSCALL_TRAP_NUM, trap_handler);
}

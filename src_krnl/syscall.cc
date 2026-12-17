// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include "hal/i386/internal.hh"
#include "hal/i386/sections.hh"
#include <kernel/core.hh>
#include <kernel/elfload.hh>
#include <kernel/hal.hh>
#include <kernel/mem/pmm.hh>
#include <kernel/mem/vmm.hh>
#include <kernel/mem/vmmflag.hh>
#include <kernel/phys.hh>
#include <kernel/result.hh>
#include <kernel/syscall.hh>
#include <kernel/tasks/process.hh>
#include <kernel/tasks/sched.hh>
#include <kernel/tasks/thread.hh>
#include <kernel/traps.hh>
#include <limits.h>
#include <new.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/base.hh>
#include <toolbox/util.hh>

static bool is_valid_vmm_alloc_args(uint32_t size, krnl::PHYS_PTR phys_base, uint32_t flags) {
    uint32_t valid_flags = krnl::VMM_MAP_FLAG_WRITE | krnl::VMM_MAP_FLAG_USER;
    long max_size = LONG_MAX - (krnl::hal::mmu_page_size - 1);
    uintptr_t rounded_size = ((uintptr_t)size + krnl::hal::mmu_page_size - 1) & ~((uintptr_t)krnl::hal::mmu_page_size - 1);
    bool has_valid_phys_base = phys_base.phys_addr == krnl::vmm::OBJ_NO_PHYS.phys_addr || phys_base.phys_addr % krnl::hal::mmu_page_size == 0;
    bool phys_range_fits = phys_base.phys_addr == krnl::vmm::OBJ_NO_PHYS.phys_addr || (rounded_size != 0 && rounded_size <= UINTPTR_MAX - phys_base.phys_addr);
    return size != 0 && size <= (uint32_t)max_size && has_valid_phys_base && phys_range_fits && (flags & ~valid_flags) == 0;
}
static bool vmm_addr_range_overflows(void *virt_base, uint32_t size) {
    uintptr_t rounded_size = ((uintptr_t)size + krnl::hal::mmu_page_size - 1) & ~((uintptr_t)krnl::hal::mmu_page_size - 1);
    return rounded_size == 0 || rounded_size > UINTPTR_MAX - (uintptr_t)virt_base;
}
static bool is_allowed_user_phys_mapping(krnl::PHYS_PTR phys_base, uint32_t size) {
    if (phys_base.phys_addr == krnl::vmm::OBJ_NO_PHYS.phys_addr) {
        return true;
    }

    uintptr_t rounded_size = ((uintptr_t)size + krnl::hal::mmu_page_size - 1) & ~((uintptr_t)krnl::hal::mmu_page_size - 1);
    uintptr_t range_end = phys_base.phys_addr + rounded_size;
    uintptr_t kernel_start = (uintptr_t)krnl::hal::kernel_phys_begin;
    uintptr_t kernel_end = (uintptr_t)krnl::hal::kernel_phys_end;
    if (phys_base.phys_addr < kernel_end && kernel_start < range_end) {
        return false;
    }
    uintptr_t io_start = 0x000a0000;
    uintptr_t io_end = 0x00100000;
    if (phys_base.phys_addr < 0x00100000) {
        return io_start <= phys_base.phys_addr && range_end <= io_end;
    }

    // Other device apertures lie outside the RAM ranges owned by the PMM.
    return !krnl::pmm::overlaps_registered_phys_range(phys_base, (long)rounded_size);
}

static void trap_handler(int trap_num, krnl::hal::TRAP_FRAME *frame) {
    (void)trap_num;
    krnl::syscall::INPUT input;
    krnl::vmm::ADDRSPACE *addrspace = krnl::vmm::current_user_addrspace();
    krnl::hal::syscall_unpack_input(&input, *frame);
    switch (input.syscall_num) {

    //==========================================================================
    // krnl::syscall::WRITE_CHAR(chr)
    //==========================================================================
    case krnl::syscall::WRITE_CHAR:
        tb_printf("\x1b[36m%c\x1b[0m", (char)input.args[0]);
        break;

    //==========================================================================
    // krnl::syscall::WRITE_CHARS(packed_chars, count)
    //==========================================================================
    case krnl::syscall::WRITE_CHARS: {
        uint32_t packed_chars = input.args[0];
        uint32_t count = input.args[1];
        if (count > 4) {
            count = 4;
        }
        tb_printf("\x1b[36m");
        for (uint32_t i = 0; i < count; i++) {
            krnl::hal::console_write((char)(packed_chars >> (i * 8)));
        }
        tb_printf("\x1b[0m");
        break;
    }

    //==========================================================================
    // <krnl::RESULT(on fail) or ptr> = krnl::syscall::VMM_ALLOC_OBJ(phys_base, size, flags)
    //==========================================================================
    case krnl::syscall::VMM_ALLOC_OBJ: {
        krnl::PHYS_PTR phys_base = input.args[0];
        uint32_t size = input.args[1];
        uint32_t flags = input.args[2];
        krnl::vmm::OBJ *obj = NULL;
        krnl::RESULT res;
        if (!is_valid_vmm_alloc_args(size, phys_base, flags)) {
            res = krnl::RESULT_ERR_INVALID_ARG;
        } else if (addrspace == NULL) {
            res = krnl::RESULT_ERR_ACCESS_VIOLATION;
        } else if (!is_allowed_user_phys_mapping(phys_base, size)) {
            res = krnl::RESULT_ERR_ACCESS_VIOLATION;
        } else {
            res = addrspace->alloc_obj(&obj, phys_base, (long)size, static_cast<krnl::VMM_MAP_FLAGS>(flags));
        }
        if (res == krnl::RESULT_OK) {
            krnl::hal::syscall_prepare_return(frame, (uint32_t)obj->virt_base);
            break;
        }
        if (obj != NULL) {
            obj->release();
        }
        krnl::hal::syscall_prepare_return(frame, res);
        break;
    }

    //==========================================================================
    // <krnl::RESULT(on fail) or ptr> = krnl::syscall::VMM_ALLOC_OBJ_AT(virt_base, phys_base, size, flags)
    //==========================================================================
    case krnl::syscall::VMM_ALLOC_OBJ_AT: {
        void *virt_base = (void *)input.args[0];
        krnl::PHYS_PTR phys_base = input.args[1];
        uint32_t size = input.args[2];
        uint32_t flags = input.args[3];
        krnl::vmm::OBJ *obj = NULL;
        krnl::RESULT res;
        if (!is_valid_vmm_alloc_args(size, phys_base, flags) || (uintptr_t)virt_base % krnl::hal::mmu_page_size != 0 || vmm_addr_range_overflows(virt_base, size)) {
            res = krnl::RESULT_ERR_INVALID_ARG;
        } else if (addrspace == NULL) {
            res = krnl::RESULT_ERR_ACCESS_VIOLATION;
        } else if (!is_allowed_user_phys_mapping(phys_base, size)) {
            res = krnl::RESULT_ERR_ACCESS_VIOLATION;
        } else {
            res = addrspace->alloc_obj_at(&obj, virt_base, phys_base, (long)size, static_cast<krnl::VMM_MAP_FLAGS>(flags));
        }
        if (res == krnl::RESULT_OK) {
            krnl::hal::syscall_prepare_return(frame, (uint32_t)obj->virt_base);
            break;
        }
        if (obj != NULL) {
            obj->release();
        }
        krnl::hal::syscall_prepare_return(frame, res);
        break;
    }

    //==========================================================================
    // krnl::syscall::VMM_FREE(obj_base)
    //==========================================================================
    case krnl::syscall::VMM_FREE: {
        void *obj_base = (void *)input.args[0];
        krnl::vmm::OBJ *found_obj = NULL;
        for (long i = 0; i < addrspace->allocated_objs.len(); i++) {
            krnl::vmm::OBJ *obj = addrspace->allocated_objs[i];
            if (obj->virt_base == obj_base) {
                found_obj = obj;
                break;
            }
        }
        if (found_obj != NULL) {
            found_obj->release();
        } else {
            tb_printf("syscall: SYSCALL_VMM_FREE: %p does not match any VM object\n", obj_base);
        }
        break;
    }

    //==========================================================================
    // krnl::syscall::IO_OUT8(port, data)
    //==========================================================================
    case krnl::syscall::IO_OUT8: {
        krnl::hal::io_out8(input.args[0], input.args[1]);
        break;
    }

    //==========================================================================
    // krnl::syscall::IO_OUT16(port, data)
    //==========================================================================
    case krnl::syscall::IO_OUT16: {
        krnl::hal::io_out16(input.args[0], input.args[1]);
        break;
    }

    //==========================================================================
    // krnl::syscall::IO_OUT32(port, data)
    //==========================================================================
    case krnl::syscall::IO_OUT32: {
        krnl::hal::io_out32(input.args[0], input.args[1]);
        break;
    }

    //==========================================================================
    // krnl::syscall::IO_IN8(port, data)
    //==========================================================================
    case krnl::syscall::IO_IN8: {
        uint8_t res = krnl::hal::io_in8(input.args[0]);
        krnl::hal::syscall_prepare_return(frame, res);
        break;
    }

    //==========================================================================
    // krnl::syscall::IO_IN16(port, data)
    //==========================================================================
    case krnl::syscall::IO_IN16: {
        uint16_t res = krnl::hal::io_in16(input.args[0]);
        krnl::hal::syscall_prepare_return(frame, res);
        break;
    }

    //==========================================================================
    // krnl::syscall::IO_IN16_REP(port, buf, len)
    //==========================================================================
    case krnl::syscall::IO_IN16_REP: {
        krnl::hal::io_in16_rep(input.args[0], (void *)input.args[1], input.args[2]);
        break;
    }

    //==========================================================================
    // krnl::syscall::IO_IN32(port, data)
    //==========================================================================
    case krnl::syscall::IO_IN32: {
        uint32_t res = krnl::hal::io_in32(input.args[0]);
        krnl::hal::syscall_prepare_return(frame, res);
        break;
    }

    //==========================================================================
    // krnl::syscall::GET_UPTIME_MS()
    //==========================================================================
    case krnl::syscall::GET_UPTIME_MS: {
        uint32_t res = krnl::get_uptime_ms(); // TODO: Deal with 64-bit number
        krnl::hal::syscall_prepare_return(frame, res);
        break;
    }

    //==========================================================================
    // krnl::syscall::PIC_POLL_IRQ(irq_mask)
    //==========================================================================
    case krnl::syscall::PIC_POLL_IRQ: {
        uint32_t res = krnl::hal::pic_poll_irq(input.args[0]);
        krnl::hal::syscall_prepare_return(frame, res);
        break;
    }

    //==========================================================================
    // krnl::syscall::PIC_UNMASK_IRQ(irq_num)
    //==========================================================================
    case krnl::syscall::PIC_UNMASK_IRQ: {
        uint32_t irq_num = input.args[0];
        krnl::RESULT res = krnl::RESULT_OK;
        if (irq_num >= 16) {
            res = krnl::RESULT_ERR_INVALID_ARG;
        } else {
            krnl::hal::i386_pic_unmask_irq(irq_num);
        }
        krnl::hal::syscall_prepare_return(frame, res);
        break;
    }
    //==========================================================================
    // krnl::syscall::LOAD_PROGRAM(program, program_len)
    //==========================================================================
    case krnl::syscall::LOAD_PROGRAM: {
        krnl::RESULT res;
        krnl::PROCESS *user_proc = NULL;
        krnl::THREAD *user_thrd = NULL;
        krnl::vmm::ADDRSPACE *kernel_addrspace = NULL;
        krnl::vmm::OBJ **prog_alias_pages = NULL;
        void *prog_alias_base = NULL;
        void *entrypoint = NULL;
        void *prog = NULL;
        long prog_len = input.args[1];
        long prog_page_count = 0;
        uintptr_t prog_addr = input.args[0];
        uintptr_t kernel_space_base = (uintptr_t)krnl::hal::mmu_kernel_space_base();
        uintptr_t prog_offset = 0;
        if (prog_len <= 0 || prog_addr >= kernel_space_base || (uintptr_t)prog_len > kernel_space_base - prog_addr) {
            res = krnl::RESULT_ERR_ILLEGAL_PTR;
            goto out;
        }
        prog_offset = prog_addr % krnl::hal::mmu_page_size;
        if ((uintptr_t)prog_len > (uintptr_t)LONG_MAX - prog_offset - (krnl::hal::mmu_page_size - 1)) {
            res = krnl::RESULT_ERR_INVALID_ARG;
            goto out;
        }
        prog_page_count = (prog_offset + prog_len + krnl::hal::mmu_page_size - 1) / krnl::hal::mmu_page_size;
        prog_alias_pages = new (NOTHROW) krnl::vmm::OBJ *[prog_page_count];
        if (prog_alias_pages == NULL) {
            res = krnl::RESULT_ERR_NOT_ENOUGH_MEM;
            goto out;
        }
        for (long i = 0; i < prog_page_count; i++) {
            prog_alias_pages[i] = NULL;
        }
        kernel_addrspace = krnl::vmm::kernel_addrspace();
        // We can't do single map_unaligned(), because the physical range may not be contiguous.
        {
            enter_critical_section();
            long mapped_len = 0;
            for (long i = 0; i < prog_page_count; i++) {
                krnl::PHYS_PTR phys_page(0);
                void *src = (void *)(prog_addr + mapped_len);
                res = krnl::hal::mmu_check_access_and_translate(&phys_page, src, krnl::VMM_MAP_FLAG_USER);
                if (res != krnl::RESULT_OK) {
                    res = krnl::RESULT_ERR_ILLEGAL_PTR;
                    break;
                }
                long map_len = krnl::hal::mmu_page_size - (phys_page.phys_addr % krnl::hal::mmu_page_size);
                if (map_len > prog_len - mapped_len) {
                    map_len = prog_len - mapped_len;
                }
                void *mapped = kernel_addrspace->map_unaligned(&prog_alias_pages[i], phys_page, map_len, krnl::VMM_MAP_FLAG_NONE);
                if (mapped == NULL) {
                    res = krnl::RESULT_ERR_NOT_ENOUGH_MEM;
                    break;
                }
                if (i == 0) {
                    prog_alias_base = mapped;
                } else if ((uintptr_t)mapped != (uintptr_t)prog_alias_base + mapped_len) {
                    prog_alias_pages[i]->release();
                    prog_alias_pages[i] = NULL;
                    res = krnl::RESULT_ERR_NOT_ENOUGH_MEM;
                    break;
                }
                mapped_len += map_len;
            }
            leave_critical_section();
        }
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        res = krnl::PROCESS::create(&user_proc, true);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        prog = prog_alias_base;
        res = krnl::elfload(&entrypoint, prog, prog_len, user_proc->addrspace);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        res = krnl::THREAD::create(&user_thrd, *user_proc, 1024 * 1024, (void (*)(void *))(uintptr_t)entrypoint, NULL);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        krnl::sched::enqueue_thread(user_thrd);
        res = krnl::RESULT_OK;
    out:
        if (prog_alias_pages != NULL) {
            for (long i = 0; i < prog_page_count; i++) {
                if (prog_alias_pages[i] != NULL) {
                    prog_alias_pages[i]->release();
                }
            }
        }
        delete[] prog_alias_pages;
        if (user_proc != NULL) {
            user_proc->release_ref();
        }
        krnl::hal::syscall_prepare_return(frame, res);
        break;
    }
    default:
        krnl::hal::syscall_prepare_return(frame, krnl::RESULT_ERR_INVALID_SYSCALL);
        break;
    }
}

void krnl::syscall::init(void) {
    krnl::traps_register_handler(krnl::hal::SYSCALL_TRAP_NUM, trap_handler);
}

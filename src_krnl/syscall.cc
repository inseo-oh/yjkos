/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "hal/i386/internal.hh"
#include "hal/i386/sections.hh"
#include <kernel/core.hh>
#include <kernel/hal.hh>
#include <kernel/mem/pmm.hh>
#include <kernel/mem/vmm.hh>
#include <kernel/mem/vmmflag.hh>
#include <kernel/phys.hh>
#include <kernel/result.hh>
#include <kernel/syscall.hh>
#include <kernel/tasks/process.hh>
#include <kernel/tasks/thread.hh>
#include <kernel/traps.hh>
#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/base.hh>

static bool is_valid_vmm_alloc_args(uint32_t size, krnl::PHYS_PTR phys_base, uint32_t flags) {
    uint32_t valid_flags = krnl::VMM_MAP_FLAG_WRITE | krnl::VMM_MAP_FLAG_USER;
    long max_size = LONG_MAX - (krnl::hal::mmu_page_size - 1);
    uintptr_t rounded_size = ((uintptr_t)size + krnl::hal::mmu_page_size - 1) & ~((uintptr_t)krnl::hal::mmu_page_size - 1);
    bool has_valid_phys_base = phys_base.addr == krnl::VMM_OBJECT_NO_PHYS.addr || phys_base.addr % krnl::hal::mmu_page_size == 0;
    bool phys_range_fits = phys_base.addr == krnl::VMM_OBJECT_NO_PHYS.addr || (rounded_size != 0 && rounded_size <= UINTPTR_MAX - phys_base.addr);
    return size != 0 && size <= (uint32_t)max_size && has_valid_phys_base && phys_range_fits && (flags & ~valid_flags) == 0;
}
static bool vmm_addr_range_overflows(void *base, uint32_t size) {
    uintptr_t rounded_size = ((uintptr_t)size + krnl::hal::mmu_page_size - 1) & ~((uintptr_t)krnl::hal::mmu_page_size - 1);
    return rounded_size == 0 || rounded_size > UINTPTR_MAX - (uintptr_t)base;
}
static bool is_allowed_user_phys_mapping(krnl::PHYS_PTR phys_base, uint32_t size) {
    if (phys_base.addr == krnl::VMM_OBJECT_NO_PHYS.addr) {
        return true;
    }

    uintptr_t rounded_size = ((uintptr_t)size + krnl::hal::mmu_page_size - 1) & ~((uintptr_t)krnl::hal::mmu_page_size - 1);
    uintptr_t range_end = phys_base.addr + rounded_size;
    uintptr_t kernel_start = (uintptr_t)krnl::hal::physical_addr_begin;
    uintptr_t kernel_end = (uintptr_t)krnl::hal::physical_addr_end;
    if (phys_base.addr < kernel_end && kernel_start < range_end) {
        return false;
    }
    uintptr_t io_start = 0x000a0000;
    uintptr_t io_end = 0x00100000;
    if (phys_base.addr < 0x00100000) {
        return io_start <= phys_base.addr && range_end <= io_end;
    }

    /* Other device apertures lie outside the RAM ranges owned by the PMM. */
    return !krnl::pmm::overlaps_registered_mem(phys_base, (long)rounded_size);
}

static void trap_handler(int trap_num, krnl::hal::TRAP_FRAME *frame) {
    (void)trap_num;
    krnl::SYSCALL_INPUT input;
    krnl::VMM_ADDRSPACE *addrspace = krnl::vmm::current_user_addrspace();
    krnl::hal::syscall_unpack_input(&input, frame);
    switch (input.func) {

    /***************************************************************************
     * krnl::syscall::WRITE_CHAR(chr)
     **************************************************************************/
    case krnl::syscall::WRITE_CHAR:
        tb_printf("\x1b[36m%c\x1b[0m", (char)input.args[0]);
        break;

    /***************************************************************************
     * krnl::syscall::WRITE_CHARS(packed_chars, count)
     **************************************************************************/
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

    /***************************************************************************
     * <krnl::RESULT(on fail) or ptr> = krnl::syscall::VMM_ALLOC_OBJECT(phys_base, size, flags)
     **************************************************************************/
    case krnl::syscall::VMM_ALLOC_OBJECT: {
        krnl::PHYS_PTR phys_base = input.args[0];
        uint32_t size = input.args[1];
        uint32_t flags = input.args[2];
        krnl::VMM_OBJECT *object = NULL;
        krnl::RESULT res;
        if (!is_valid_vmm_alloc_args(size, phys_base, flags)) {
            res = krnl::RESULT_ERR_INVALID_ARGUMENT;
        } else if (addrspace == NULL) {
            res = krnl::RESULT_ERR_ACCESS_VIOLATION;
        } else if (!is_allowed_user_phys_mapping(phys_base, size)) {
            res = krnl::RESULT_ERR_ACCESS_VIOLATION;
        } else {
            res = krnl::vmm::alloc_object(&object, addrspace, phys_base, (long)size, static_cast<krnl::VMM_MAP_FLAGS>(flags));
        }
        if (res == krnl::RESULT_OK) {
            krnl::hal::syscall_prepare_return(frame, (uint32_t)object->base);
            break;
        }
        if (object != NULL) {
            krnl::vmm::free(object);
        }
        krnl::hal::syscall_prepare_return(frame, res);
        break;
    }

    /***************************************************************************
     * <krnl::RESULT(on fail) or ptr> = krnl::syscall::VMM_ALLOC_OBJECT_AT(virt_base, phys_base, size, flags)
     **************************************************************************/
    case krnl::syscall::VMM_ALLOC_OBJECT_AT: {
        void *virt_base = (void *)input.args[0];
        krnl::PHYS_PTR phys_base = input.args[1];
        uint32_t size = input.args[2];
        uint32_t flags = input.args[3];
        krnl::VMM_OBJECT *object = NULL;
        krnl::RESULT res;
        if (!is_valid_vmm_alloc_args(size, phys_base, flags) || (uintptr_t)virt_base % krnl::hal::mmu_page_size != 0 || vmm_addr_range_overflows(virt_base, size)) {
            res = krnl::RESULT_ERR_INVALID_ARGUMENT;
        } else if (addrspace == NULL) {
            res = krnl::RESULT_ERR_ACCESS_VIOLATION;
        } else if (!is_allowed_user_phys_mapping(phys_base, size)) {
            res = krnl::RESULT_ERR_ACCESS_VIOLATION;
        } else {
            res = krnl::vmm::alloc_object_at(&object, addrspace, virt_base, phys_base, (long)size, static_cast<krnl::VMM_MAP_FLAGS>(flags));
        }
        if (res == krnl::RESULT_OK) {
            krnl::hal::syscall_prepare_return(frame, (uint32_t)object->base);
            break;
        }
        if (object != NULL) {
            krnl::vmm::free(object);
        }
        krnl::hal::syscall_prepare_return(frame, res);
        break;
    }

    /***************************************************************************
     * krnl::syscall::VMM_FREE(ptr)
     **************************************************************************/
    case krnl::syscall::VMM_FREE: {
        void *ptr = (void *)input.args[0];
        krnl::VMM_OBJECT *found_object = NULL;
        for (long i = 0; i < addrspace->allocated_objects.len(); i++) {
            krnl::VMM_OBJECT *object = &addrspace->allocated_objects[i];
            if (object->base == ptr) {
                found_object = object;
                break;
            }
        }
        if (found_object != NULL) {
            krnl::vmm::free(found_object);
        } else {
            tb_printf("syscall: SYSCALL_VMM_FREE: %p does not match any VM object\n", ptr);
        }
        break;
    }

    /***************************************************************************
     * krnl::syscall::IO_OUT8(port, data)
     **************************************************************************/
    case krnl::syscall::IO_OUT8: {
        krnl::hal::io_out8(input.args[0], input.args[1]);
        break;
    }

    /***************************************************************************
     * krnl::syscall::IO_OUT16(port, data)
     **************************************************************************/
    case krnl::syscall::IO_OUT16: {
        krnl::hal::io_out16(input.args[0], input.args[1]);
        break;
    }

    /***************************************************************************
     * krnl::syscall::IO_OUT32(port, data)
     **************************************************************************/
    case krnl::syscall::IO_OUT32: {
        krnl::hal::io_out32(input.args[0], input.args[1]);
        break;
    }

    /***************************************************************************
     * krnl::syscall::IO_IN8(port, data)
     **************************************************************************/
    case krnl::syscall::IO_IN8: {
        uint8_t res = krnl::hal::io_in8(input.args[0]);
        krnl::hal::syscall_prepare_return(frame, res);
        break;
    }

    /***************************************************************************
     * krnl::syscall::IO_IN16(port, data)
     **************************************************************************/
    case krnl::syscall::IO_IN16: {
        uint16_t res = krnl::hal::io_in16(input.args[0]);
        krnl::hal::syscall_prepare_return(frame, res);
        break;
    }

    /***************************************************************************
     * krnl::syscall::IO_IN16_REP(port, buf, len)
     ***************************************************************************/
    case krnl::syscall::IO_IN16_REP: {
        krnl::hal::io_in16_rep(input.args[0], (void *)input.args[1], input.args[2]);
        break;
    }

    /***************************************************************************
     * krnl::syscall::IO_IN32(port, data)
     **************************************************************************/
    case krnl::syscall::IO_IN32: {
        uint32_t res = krnl::hal::io_in32(input.args[0]);
        krnl::hal::syscall_prepare_return(frame, res);
        break;
    }

    /***************************************************************************
     * krnl::syscall::GET_TICKTIME()
     **************************************************************************/
    case krnl::syscall::GET_TICKTIME: {
        uint32_t res = krnl::load_ticktime(); /* TODO: Deal with 64-bit number */
        krnl::hal::syscall_prepare_return(frame, res);
        break;
    }

    /***************************************************************************
     * krnl::syscall::PIC_POLL_IRQ(irq_mask)
     **************************************************************************/
    case krnl::syscall::PIC_POLL_IRQ: {
        uint32_t res = krnl::hal::pic_poll_irq(input.args[0]);
        krnl::hal::syscall_prepare_return(frame, res);
        break;
    }

    /***************************************************************************
     * krnl::syscall::PIC_UNMASK_IRQ(irq_num)
     **************************************************************************/
    case krnl::syscall::PIC_UNMASK_IRQ: {
        uint32_t irq_num = input.args[0];
        krnl::RESULT res = krnl::RESULT_OK;
        if (irq_num >= 16) {
            res = krnl::RESULT_ERR_INVALID_ARGUMENT;
        } else {
            krnl::hal::i386_pic_unmask_irq(irq_num);
        }
        krnl::hal::syscall_prepare_return(frame, res);
        break;
    }
    default:
        krnl::hal::syscall_prepare_return(frame, krnl::RESULT_ERR_INVALID_SYSTEM_CALL);
        break;
    }
}

void krnl::syscall_init(void) {
    krnl::traps_register_handler(krnl::hal::SYSCALL_TRAP_NUMBER, trap_handler);
}

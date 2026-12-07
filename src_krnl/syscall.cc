/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <kernel/core.hh>
#include <kernel/hal.hh>
#include <kernel/mem/vmm.hh>
#include <kernel/phys.hh>
#include <kernel/result.hh>
#include <kernel/syscall.hh>
#include <kernel/tasks/process.hh>
#include <kernel/tasks/thread.hh>
#include <kernel/traps.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/base.hh>

static void trap_handler(int trap_num, krnl::hal::TRAP_FRAME *frame) {
    (void)trap_num;
    krnl::SYSCALL_INPUT input;
    krnl::VMM_ADDRSPACE *addrspace = krnl::vmm::current_user_addrspace();
    krnl::hal::syscall_unpack_input(&input, frame);
    switch (input.func) {

    /***************************************************************************
     * krnl::syscall::write_char(chr)
     **************************************************************************/
    case krnl::syscall::write_char:
        tb_printf("%c", (char)input.args[0]);
        break;

    /***************************************************************************
     * <krnl::RESULT(on fail) or ptr> = krnl::syscall::vmm_alloc_object(phys_base, size, flags)
     **************************************************************************/
    case krnl::syscall::vmm_alloc_object: {
        krnl::PHYS_PTR phys_base = input.args[0];
        uint32_t size = input.args[1];
        uint32_t flags = input.args[2];
        /* TODO: Validate arguments (especially size <= LONG_MAX) */
        krnl::VMM_OBJECT *object = NULL;
        krnl::RESULT res = krnl::vmm::alloc_object(&object, addrspace, phys_base, size, static_cast<krnl::VMM_MAP_FLAGS>(flags));
        if (res != krnl::RESULT_OK) {
            goto vm_alloc_out;
        }
    vm_alloc_out:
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
     * <krnl::RESULT(on fail) or ptr> = krnl::syscall::vmm_alloc_object_at(virt_base, phys_base, size, flags)
     **************************************************************************/
    case krnl::syscall::vmm_alloc_object_at: {
        void *virt_base = (void *)input.args[0];
        krnl::PHYS_PTR phys_base = input.args[1];
        uint32_t size = input.args[2];
        uint32_t flags = input.args[3];
        /* TODO: Validate arguments (especially size <= LONG_MAX) */
        krnl::VMM_OBJECT *object = NULL;
        krnl::RESULT res = krnl::vmm::alloc_object_at(&object, addrspace, virt_base, phys_base, size, static_cast<krnl::VMM_MAP_FLAGS>(flags));
        if (res != krnl::RESULT_OK) {
            goto vm_alloc_at_out;
        }
    vm_alloc_at_out:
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
     * krnl::syscall::vmm_free(ptr)
     **************************************************************************/
    case krnl::syscall::vmm_free: {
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
     * krnl::syscall::io_out8(port, data)
     **************************************************************************/
    case krnl::syscall::io_out8: {
        krnl::hal::io_out8(input.args[0], input.args[1]);
        break;
    }

    /***************************************************************************
     * krnl::syscall::io_out16(port, data)
     **************************************************************************/
    case krnl::syscall::io_out16: {
        krnl::hal::io_out16(input.args[0], input.args[1]);
        break;
    }

    /***************************************************************************
     * krnl::syscall::io_out32(port, data)
     **************************************************************************/
    case krnl::syscall::io_out32: {
        krnl::hal::io_out32(input.args[0], input.args[1]);
        break;
    }

    /***************************************************************************
     * krnl::syscall::io_in8(port, data)
     **************************************************************************/
    case krnl::syscall::io_in8: {
        uint8_t res = krnl::hal::io_in8(input.args[0]);
        krnl::hal::syscall_prepare_return(frame, res);
        break;
    }

    /***************************************************************************
     * krnl::syscall::io_in16(port, data)
     **************************************************************************/
    case krnl::syscall::io_in16: {
        uint16_t res = krnl::hal::io_in16(input.args[0]);
        krnl::hal::syscall_prepare_return(frame, res);
        break;
    }

    /***************************************************************************
     * krnl::syscall::io_in32(port, data)
     **************************************************************************/
    case krnl::syscall::io_in32: {
        uint32_t res = krnl::hal::io_in32(input.args[0]);
        krnl::hal::syscall_prepare_return(frame, res);
        break;
    }

    /***************************************************************************
     * krnl::syscall::get_ticktime()
     **************************************************************************/
    case krnl::syscall::get_ticktime: {
        uint32_t res = krnl::load_ticktime(); /* TODO: Deal with 64-bit number */
        krnl::hal::syscall_prepare_return(frame, res);
        break;
    }

    /***************************************************************************
     * krnl::syscall::pic_poll_irq(irq_mask)
     **************************************************************************/
    case krnl::syscall::pic_poll_irq: {
        uint32_t res = krnl::hal::pic_poll_irq(input.args[0]);
        krnl::hal::syscall_prepare_return(frame, res);
        break;
    }
    }
}

void krnl::syscall_init(void) {
    krnl::traps_register_handler(krnl::hal::syscall_trap_number, trap_handler);
}

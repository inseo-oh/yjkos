// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once

#include <kernel/mem/vmm.h>
#include <kernel/phys.h>
#include <kernel/result.h>
#include <kernel/syscall.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef uint16_t HAL_PORT_ADDR;
typedef struct HAL_ADDRSPACE HAL_ADDRSPACE;
typedef struct HAL_THREAD HAL_THREAD;
typedef struct HAL_TRAP_FRAME HAL_TRAP_FRAME;

typedef struct HAL_SERIAL {
    long master_clock;
    HAL_PORT_ADDR base_port_addr;
} HAL_SERIAL;

void hal_serial_init(HAL_SERIAL *self, long baud_rate);
void hal_serial_write_byte(HAL_SERIAL *self, int byte);
int hal_serial_read_byte(HAL_SERIAL *self);
RESULT hal_serial_try_run_loopback_test(HAL_SERIAL const *self);

// hal_console =================================================================

void hal_console_write(int chr);
int hal_console_read(void);

// hal_io ======================================================================

void hal_io_out8(HAL_PORT_ADDR port, uint8_t val);
void hal_io_out16(HAL_PORT_ADDR port, uint16_t val);
void hal_io_out32(HAL_PORT_ADDR port, uint32_t val);
uint8_t hal_io_in8(HAL_PORT_ADDR port);
uint16_t hal_io_in16(HAL_PORT_ADDR port);
uint32_t hal_io_in32(HAL_PORT_ADDR port);
void hal_io_in16_rep(HAL_PORT_ADDR port, void *buf, size_t len);

// hal_mmu =====================================================================

extern long hal_mmu_page_size;
void *hal_mmu_scratch_map_base(void);
void *hal_mmu_kernel_vm_start(void);
void *hal_mmu_kernel_vm_end(void);
void *hal_mmu_kernel_space_base(void);
RESULT hal_mmu_check_access_and_translate(PHYS_PTR *phys_addr_out, void *virt_ptr, VMM_MAP_FLAGS flags);
RESULT hal_mmu_virt_to_phys(PHYS_PTR *phys_addr_out, void *virt_ptr);
RESULT hal_mmu_map(void *virt_base, PHYS_PTR phys_base, long page_count, VMM_MAP_FLAGS flags);
RESULT hal_mmu_remap(void *virt_base, long page_count, VMM_MAP_FLAGS flags);
RESULT hal_mmu_unmap(void *virt_base, long page_count);
void hal_mmu_scratch_map(PHYS_PTR phys_base);
RESULT hal_mmu_create_addrspace(HAL_ADDRSPACE **addrspace_out, void *virt_base, long page_count, bool is_user);
void hal_mmu_delete_addrspace(HAL_ADDRSPACE *self);
void hal_mmu_snapshot_current_to_addrspace(HAL_ADDRSPACE *self);
void hal_mmu_load_from_addrspace(HAL_ADDRSPACE const *self);

// system_reboot ===============================================================

void hal_system_reboot(void);

// hal_trap ====================================================================

void hal_trap_dump_frame(HAL_TRAP_FRAME const *frame);

// hal_stacktrace ==============================================================

void hal_stacktrace_for_trap_frame(HAL_TRAP_FRAME const *frame);
void hal_stacktrace_for_current(void);

// hal_syscall =================================================================

extern uint32_t HAL_SYSCALL_TRAP_NUM;
void hal_syscall_unpack_input(SYSCALL_INPUT *input_out, HAL_TRAP_FRAME const *frame);
void hal_syscall_prepare_return(HAL_TRAP_FRAME *frame_out, uint32_t result);

// thread ======================================================================

RESULT hal_thread_create(HAL_THREAD **thread_out, uint32_t *init_stack_base, long init_stack_size, void (*entry)(void *), void *entry_data, bool is_user);
void hal_thread_destroy(HAL_THREAD *self);
void hal_thread_switch_to(HAL_THREAD *from, HAL_THREAD *to);

// pic =========================================================================

uint32_t hal_pic_poll_irq(uint32_t irq_mask);

// Misc ========================================================================

void hal_cpu_cli(void);
void hal_cpu_sti(void);
bool hal_cpu_is_irq_enabled(void);
void hal_cpu_hlt(void);
void hal_cpu_flush_tlb(void);

#define enter_critical_section() \
    bool crit_irq_saved_state__ = hal_cpu_is_irq_enabled(); \
    hal_cpu_cli()
#define leave_critical_section() \
    do { \
        if (crit_irq_saved_state__) { \
            hal_cpu_sti(); \
        } \
    } while (0)

/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef YJKERNEL_KERNEL_HAL_H__
#define YJKERNEL_KERNEL_HAL_H__
#include <kernel/kernel.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* hal_console ****************************************************************/

void hal_console_write(int chr);
int hal_console_read(void);

/* hal_io *********************************************************************/

typedef uint16_t HAL_PORT_ADDR;

void hal_io_out8(HAL_PORT_ADDR port, uint8_t val);
void hal_io_out16(HAL_PORT_ADDR port, uint16_t val);
void hal_io_out32(HAL_PORT_ADDR port, uint32_t val);
uint8_t hal_io_in8(HAL_PORT_ADDR port);
uint16_t hal_io_in16(HAL_PORT_ADDR port);
uint32_t hal_io_in32(HAL_PORT_ADDR port);
void hal_io_in16_rep(HAL_PORT_ADDR port, void *buf, size_t len);

/* hal_mmu ********************************************************************/

extern long hal_mmu_page_size;
void *hal_mmu_scratch_map_base(void);
void *hal_mmu_kernel_vm_start(void);
void *hal_mmu_kernel_vm_end(void);
void *hal_kernel_space_base(void);
RESULT hal_mmu_emulate(PHYS_PTR *ptr_out, void *virt_ptr, VMM_MAP_FLAGS flags);
RESULT hal_mmu_virtual_to_physical(PHYS_PTR *ptr_out, void *virt_ptr);
RESULT hal_mmu_map(void *virt_base, PHYS_PTR phys_base, long page_count, VMM_MAP_FLAGS flags);
RESULT hal_mmu_remap(void *virt_base, long page_count, VMM_MAP_FLAGS flags);
RESULT hal_mmu_unmap(void *virt_base, long page_count);
void hal_mmu_scratch_map(PHYS_PTR phys_base, bool cache_inhibit);

typedef struct hal_addrspace HAL_ADDRSPACE;
RESULT hal_mmu_create_addrspace(HAL_ADDRSPACE **addrspace_out, void *base, long page_count, bool is_user);
void hal_mmu_delete_addrspace(HAL_ADDRSPACE *addrspace);
void hal_mmu_snapshot_current_to_addrspace(HAL_ADDRSPACE *self);
void hal_mmu_load_from_addrspace(HAL_ADDRSPACE const *self);

/* hal_reboot *****************************************************************/
void hal_reboot(void);

/* hal_serial *****************************************************************/

typedef struct {
    long master_clock;
    HAL_PORT_ADDR base_addr;
} HAL_SERIAL;

RESULT hal_try_run_loopback_test(HAL_SERIAL const *self);
void hal_serial_init(HAL_SERIAL *self, long baud_rate);
void hal_serial_write_byte(HAL_SERIAL *self, int byte);
int hal_serial_read_byte(HAL_SERIAL *self);

/* hal_trap *******************************************************************/
typedef struct hal_trap_frame HAL_TRAP_FRAME;

/* hal_stacktrace **************************************************************/
void hal_stacktrace_for_trap_frame(HAL_TRAP_FRAME const *frame);
void hal_stacktrace_for_current(void);

/* hal_syscall ****************************************************************/

extern uint32_t hal_syscall_trap_number;

void hal_syscall_unpack_input(SYSCALL_INPUT *args_out, HAL_TRAP_FRAME const *frame);
void hal_syscall_prepare_return(HAL_TRAP_FRAME *frame_out, uint32_t result);

/* hal_thread *****************************************************************/

typedef struct hal_thread HAL_THREAD;
RESULT hal_thread_create(HAL_THREAD **thread_out, uint32_t *init_stack_base, long init_stack_size, void (*entry)(void *), void *data, bool is_user);
void hal_thread_delete(HAL_THREAD *thread);
void hal_thread_switch(HAL_THREAD *from, HAL_THREAD *to);

/* Misc ***********************************************************************/
void hal_cli(void);
void hal_sti(void);
bool hal_is_irq_enabled(void);
void hal_hlt(void);
void hal_invlpg(void *ptr);
void hal_flush_tlb(void);

#define enter_critical_section()                        \
    bool crit_irq_saved_state__ = hal_is_irq_enabled(); \
    hal_cli();

#define leave_critical_section()  \
    if (crit_irq_saved_state__) { \
        hal_sti();                \
    }

#endif
/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

#ifndef YJKERNEL_KERNEL_HAL_H__
#define YJKERNEL_KERNEL_HAL_H__
#include <kernel/mem/vmmflag.hh>
#include <kernel/phys.hh>
#include <kernel/result.hh>
#include <kernel/syscall.hh>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

namespace krnl {

namespace hal {

struct TRAP_FRAME;

typedef uint16_t PORT_ADDR;

struct ADDRSPACE;

struct SERIAL {
    long master_clock;
    PORT_ADDR base_port_addr;

    void init(long baud_rate);

    void write_byte(int byte);

    int read_byte(void);

    krnl::RESULT try_run_loopback_test(void) const;
};

struct THREAD;

/* hal_console ****************************************************************/

void console_write(int chr);
int console_read(void);

/* hal_io *********************************************************************/

void io_out8(PORT_ADDR port, uint8_t val);

void io_out16(PORT_ADDR port, uint16_t val);

void io_out32(PORT_ADDR port, uint32_t val);

uint8_t io_in8(PORT_ADDR port);

uint16_t io_in16(PORT_ADDR port);

uint32_t io_in32(PORT_ADDR port);

void io_in16_rep(PORT_ADDR port, void *buf, size_t len);

/* hal_mmu ********************************************************************/

extern long mmu_page_size;

void *mmu_scratch_map_base(void);
void *mmu_kernel_vm_start(void);
void *mmu_kernel_vm_end(void);
void *mmu_kernel_space_base(void);

krnl::RESULT mmu_check_access_and_translate(krnl::PHYS_PTR *phys_addr_out, void *virt_ptr, krnl::VMM_MAP_FLAGS flags);

krnl::RESULT mmu_virt_to_phys(krnl::PHYS_PTR *phys_addr_out, void *virt_ptr);

krnl::RESULT mmu_map(void *virt_base, krnl::PHYS_PTR phys_base, long page_count, krnl::VMM_MAP_FLAGS flags);

krnl::RESULT mmu_remap(void *virt_base, long page_count, krnl::VMM_MAP_FLAGS flags);

krnl::RESULT mmu_unmap(void *virt_base, long page_count);

void mmu_scratch_map(krnl::PHYS_PTR phys_base);

krnl::RESULT mmu_create_addrspace(ADDRSPACE **addrspace_out, void *virt_base, long page_count, bool is_user);

void mmu_delete_addrspace(ADDRSPACE *self);

void mmu_snapshot_current_to_addrspace(ADDRSPACE &self);
void mmu_load_from_addrspace(ADDRSPACE const &self);

/* system_reboot **************************************************************/

void system_reboot(void);

/* hal_trap *******************************************************************/

void trap_dump_frame(krnl::hal::TRAP_FRAME const &frame);

/* hal_stacktrace **************************************************************/

void stacktrace_for_trap_frame(krnl::hal::TRAP_FRAME const &frame);

void stacktrace_for_current(void);

/* hal_syscall ****************************************************************/

extern uint32_t SYSCALL_TRAP_NUM;

void syscall_unpack_input(krnl::SYSCALL_INPUT *input_out, krnl::hal::TRAP_FRAME const &frame);

void syscall_prepare_return(krnl::hal::TRAP_FRAME *frame_out, uint32_t result);

/* thread *********************************************************************/

krnl::RESULT thread_create(THREAD **thread_out, uint32_t *init_stack_base, long init_stack_size, void (*entry)(void *), void *entry_data, bool is_user);

void thread_destroy(THREAD *self);

void thread_switch_to(THREAD &from, THREAD &to);

/* PIC ************************************************************************/

uint32_t pic_poll_irq(uint32_t irq_mask);

/* Misc ***********************************************************************/

void cpu_cli(void);
void cpu_sti(void);
bool cpu_is_irq_enabled(void);
void cpu_hlt(void);
void cpu_flush_tlb(void);

} // namespace hal

} // namespace krnl

#define enter_critical_section()                                   \
    bool crit_irq_saved_state__ = krnl::hal::cpu_is_irq_enabled(); \
    krnl::hal::cpu_cli();

#define leave_critical_section()  \
    if (crit_irq_saved_state__) { \
        krnl::hal::cpu_sti();     \
    }

#endif

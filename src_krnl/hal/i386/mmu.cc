/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <new.hh>
#include "internal.hh"
#include "sections.hh"
#include <kernel/hal.hh>
#include <kernel/result.hh>
#include <kernel/phys.hh>
#include <kernel/mem/vmm.hh>
#include <kernel/util.hh>
#include <kernel/mem/pmm.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.hh>
#include <toolbox/base.hh>
#include <toolbox/util.hh>

long krnl::hal::mmu_page_size = HAL_I386_MMU_PAGE_SIZE;

static const int entry_bit_mask = 0x3ff;

static const int offset_bit_offset = 0;
static const int offset_bit_mask = 0xfff;

static const int pte_bit_offset = 12;
static const int pte_bit_mask = (entry_bit_mask << pte_bit_offset);

static const int pde_bit_offset = 22;
static const int pde_bit_mask = (entry_bit_mask << pde_bit_offset);

static void *make_virtual_addr(uint32_t pde, uint32_t pte, uint32_t offset) {
    return (void *)((pde << pde_bit_offset) | (pte << pte_bit_offset) | (offset << offset_bit_offset));
}
static uint32_t volatile *pagedir_pd_base(void) {
    return static_cast<uint32_t volatile *>(make_virtual_addr(HAL_I386_MMU_PAGEDIR_PDE, HAL_I386_MMU_PAGEDIR_PDE, 0));
}
static uint32_t volatile *pagedir_pt_base(int pde_index) {
    return static_cast<uint32_t volatile *>(make_virtual_addr(HAL_I386_MMU_PAGEDIR_PDE, pde_index, 0));
}
static uint32_t read_pde(int index) {
    return pagedir_pd_base()[index];
}
static void write_pde(int index, uint32_t value) {
    pagedir_pd_base()[index] = value;
}
static uint32_t volatile *pte_base(int pde_index, int pte_index) {
    return &pagedir_pt_base(pde_index)[pte_index];
}
static uint32_t read_pte(int pde_index, int pte_index) {
    return *pte_base(pde_index, pte_index);
}
static void write_pte(int pde_index, int pte_index, uint32_t value) {
    *pte_base(pde_index, pte_index) = value;
}

/******************************************************************************/

static void *kernel_space_base(void) {
    return make_virtual_addr(HAL_I386_MMU_KERNEL_PDE_START, 0, 0);
}
void *krnl::hal::mmu_scratch_map_base(void) {
    return make_virtual_addr(HAL_I386_MMU_SCRATCH_PDE, HAL_I386_MMU_SCRATCH_PTE, 0);
}
static void *kernel_image_addr_end = krnl::hal::kernel_virtual_addr_end;
void *krnl::hal::mmu_kernel_vm_start(void) {
    return kernel_image_addr_end;
}
void *krnl::hal::mmu_kernel_vm_end(void) {
    return (void *)((uint32_t)krnl::hal::mmu_scratch_map_base() - 1);
}
void *krnl::hal::mmu_kernel_space_base(void) {
    return (void *)((uintptr_t)HAL_I386_MMU_KERNEL_PDE_START * (uintptr_t)HAL_I386_MMU_MAX_MEMORY_PER_PDE);
}
static int pde_index_of(void *ptr) {
    return ((uint32_t)ptr & pde_bit_mask) >> pde_bit_offset;
}
static int pte_index_of(void *ptr) {
    return ((uint32_t)ptr & pte_bit_mask) >> pte_bit_offset;
}

#define assert_addr_valid(_addr, _page_count)                                                                                      \
    tb_assert(0 < (_page_count));                                                                                                  \
    tb_assert(!krnl_mul_will_overflow((size_t)(_page_count), HAL_I386_MMU_PAGE_SIZE, SIZE_MAX) && "page count overflows address size"); \
    tb_assert(!krnl_add_will_overflow(_addr, (size_t)(_page_count) * HAL_I386_MMU_PAGE_SIZE, SIZE_MAX) && "address range overflows");

static krnl::RESULT create_page_directory(int pde_index) {
    krnl::RESULT result;
    krnl::ALLOCATED_PAGE_INFO info(0, 0);
    result = krnl::pmm::malloc(&info, 1);
    if (result != krnl::RESULT_OK) {
        return result;
    }
    write_pde(pde_index, info.base.addr | HAL_I386_MMU_PDE_FLAG_P | HAL_I386_MMU_PDE_FLAG_RW | HAL_I386_MMU_PDE_FLAG_US);
    for (int i = 0; i < HAL_I386_MMU_ENTRY_COUNT; i++) {
        write_pte(pde_index, i, 0);
    }
    /* Flush TLB just to be safe */
    krnl::hal::cpu_flush_tlb();
    return krnl::RESULT_OK;
}
static void map_single_page(void *virt_ptr, krnl::PHYS_PTR phys_ptr, krnl::VMM_MAP_FLAGS flags) {
    int pde_index = pde_index_of(virt_ptr);
    int pte_index = pte_index_of(virt_ptr);
    uint32_t old_pte = read_pte(pde_index, pte_index);
    bool should_flush = false;
    if (old_pte & HAL_I386_MMU_PTE_FLAG_P) {
        /* See if we need to invalidate old TLB *******************************/
        if ((old_pte & HAL_I386_MMU_PTE_FLAG_RW) && !(flags & krnl::VMM_MAP_FLAG_WRITE)) {
            should_flush = true;
        }
        if ((old_pte & HAL_I386_MMU_PTE_FLAG_US) && !(flags & krnl::VMM_MAP_FLAG_USER)) {
            should_flush = true;
        }
        uint32_t old_addr = old_pte & ~0xfff;
        if (old_addr != phys_ptr.addr) {
            should_flush = true;
        }
    }
    /* Map the page ***********************************************************/
    uint32_t pte_val = phys_ptr.addr | HAL_I386_MMU_PTE_FLAG_P;
    if (flags & krnl::VMM_MAP_FLAG_WRITE) {
        pte_val |= HAL_I386_MMU_PTE_FLAG_RW;
    }
    if (flags & krnl::VMM_MAP_FLAG_USER) {
        pte_val |= HAL_I386_MMU_PTE_FLAG_US;
    }
    write_pte(pde_index, pte_index, pte_val);
    if (should_flush) {
        krnl::hal::cpu_flush_tlb();
    }
}
static krnl::RESULT check_presence(void *virt_ptr) {
    int pde_index = pde_index_of(virt_ptr);
    int pte_index = pte_index_of(virt_ptr);
    uint32_t pd_entry = read_pde(pde_index);
    if (!(pd_entry & HAL_I386_MMU_PDE_FLAG_P)) {
        return krnl::RESULT_ERR_NON_PRESENT_PAGE;
    }
    uint32_t old_pte = read_pte(pde_index, pte_index);
    if (!(old_pte & HAL_I386_MMU_PTE_FLAG_P)) {
        return krnl::RESULT_ERR_NON_PRESENT_PAGE;
    }
    return krnl::RESULT_OK;
}
static void remap_single_page(void *virt_ptr, krnl::VMM_MAP_FLAGS flags) {
    int pde_index = pde_index_of(virt_ptr);
    int pte_index = pte_index_of(virt_ptr);
    uint32_t old_pte = read_pte(pde_index, pte_index);
    bool should_flush = false;
    tb_assert(old_pte & HAL_I386_MMU_PTE_FLAG_P);
    /* See if we need to invalidate old TLB ***********************************/
    if ((old_pte & HAL_I386_MMU_PTE_FLAG_RW) && !(flags & krnl::VMM_MAP_FLAG_WRITE)) {
        should_flush = true;
    }
    if ((old_pte & HAL_I386_MMU_PTE_FLAG_US) && !(flags & krnl::VMM_MAP_FLAG_USER)) {
        should_flush = true;
    }
    /* Update the table *******************************************************/
    uint32_t old_addr = old_pte & ~0xfff;
    uint32_t pte_val = old_addr | HAL_I386_MMU_PTE_FLAG_P;
    if (flags & krnl::VMM_MAP_FLAG_WRITE) {
        pte_val |= HAL_I386_MMU_PTE_FLAG_RW;
    }
    if (flags & krnl::VMM_MAP_FLAG_USER) {
        pte_val |= HAL_I386_MMU_PTE_FLAG_US;
    }
    write_pte(pde_index, pte_index, pte_val);
    if (should_flush) {
        krnl::hal::cpu_flush_tlb();
    }
}
krnl::RESULT krnl::hal::mmu_emulate(krnl::PHYS_PTR *ptr_out, void *virt_ptr, krnl::VMM_MAP_FLAGS flags) {
    int pde = pde_index_of(virt_ptr);
    int pte = pte_index_of(virt_ptr);
    uint32_t pd_entry = read_pde(pde);
    if (!(pd_entry & HAL_I386_MMU_PDE_FLAG_P)) {
        return krnl::RESULT_ERR_NON_PRESENT_PAGE;
    }
    if (!(pd_entry & HAL_I386_MMU_PDE_FLAG_RW) && (flags & krnl::VMM_MAP_FLAG_WRITE)) {
        return krnl::RESULT_ERR_ACCESS_VIOLATION;
    }
    if (!(pd_entry & HAL_I386_MMU_PDE_FLAG_US) && (flags & krnl::VMM_MAP_FLAG_USER)) {
        return krnl::RESULT_ERR_ACCESS_VIOLATION;
    }
    uint32_t pt_entry = read_pte(pde, pte);
    if (!(pt_entry & HAL_I386_MMU_PTE_FLAG_P)) {
        return krnl::RESULT_ERR_NON_PRESENT_PAGE;
    }
    if (!(pt_entry & HAL_I386_MMU_PTE_FLAG_RW) && (flags & krnl::VMM_MAP_FLAG_WRITE)) {
        return krnl::RESULT_ERR_ACCESS_VIOLATION;
    }
    if (!(pt_entry & HAL_I386_MMU_PTE_FLAG_US) && (flags & krnl::VMM_MAP_FLAG_USER)) {
        return krnl::RESULT_ERR_ACCESS_VIOLATION;
    }
    ptr_out->addr = ((pt_entry & ~0xfff) + ((uint32_t)virt_ptr & 0xfff));
    return krnl::RESULT_OK;
}
krnl::RESULT krnl::hal::mmu_virtual_to_physical(krnl::PHYS_PTR *ptr_out, void *virt_ptr) {
    int pde = pde_index_of(virt_ptr);
    int pte = pte_index_of(virt_ptr);
    uint32_t pd_entry = read_pde(pde);
    if (!(pd_entry & HAL_I386_MMU_PDE_FLAG_P)) {
        return krnl::RESULT_ERR_NON_PRESENT_PAGE;
    }
    uint32_t pt_entry = read_pte(pde, pte);
    if (!(pt_entry & HAL_I386_MMU_PTE_FLAG_P)) {
        return krnl::RESULT_ERR_NON_PRESENT_PAGE;
    }
    ptr_out->addr = ((pt_entry & ~0xfff) + ((uint32_t)virt_ptr & 0xfff));
    return krnl::RESULT_OK;
}
krnl::RESULT krnl::hal::mmu_map(void *virt_base, krnl::PHYS_PTR phys_base, long page_count, krnl::VMM_MAP_FLAGS flags) {
    krnl::RESULT res;
    bool pd_created = false;

    tb_assert(!krnl::hal::cpu_is_irq_enabled());
    assert_addr_valid((uint32_t)virt_base, page_count);
    assert_addr_valid(phys_base.addr, page_count);
    tb_assert(tb::util::is_aligned(phys_base.addr, HAL_I386_MMU_PAGE_SIZE));
    for (long i = 0; i < page_count; i++) {
        void *virt_ptr = (void *)((uint32_t)virt_base + (i * HAL_I386_MMU_PAGE_SIZE));
        long pde_index = pde_index_of(virt_ptr);
        uint32_t pd_entry = read_pde(pde_index);
        if (pd_entry & HAL_I386_MMU_PDE_FLAG_P) {
            continue;
        }
        /* Create new Page Directory */
        res = create_page_directory(pde_index);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        pd_created = true;
    }
    /* Map pages **************************************************************/
    for (long i = 0; i < page_count; i++) {
        void *virt_ptr = (void *)((uint32_t)virt_base + (i * HAL_I386_MMU_PAGE_SIZE));
        krnl::PHYS_PTR phys_ptr = ((uint32_t)phys_base.addr + (i * HAL_I386_MMU_PAGE_SIZE));
        map_single_page(virt_ptr, phys_ptr, flags);
    }
    res = krnl::RESULT_OK;
out:
    if (pd_created) {
        /* TODO: Remove unused PD entries */
    }
    return res;
}
krnl::RESULT krnl::hal::mmu_remap(void *virt_base, long page_count, krnl::VMM_MAP_FLAGS flags) {
    krnl::RESULT res;

    tb_assert(!krnl::hal::cpu_is_irq_enabled());
    assert_addr_valid((uint32_t)virt_base, page_count);
    for (long i = 0; i < page_count; i++) {
        void *virt_ptr = (void *)((uint32_t)virt_base + (i * HAL_I386_MMU_PAGE_SIZE));
        res = check_presence(virt_ptr);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
    }
    for (long i = 0; i < page_count; i++) {
        void *virt_ptr = (void *)((uint32_t)virt_base + (i * HAL_I386_MMU_PAGE_SIZE));
        remap_single_page(virt_ptr, flags);
    }
    res = krnl::RESULT_OK;
out:
    return res;
}
krnl::RESULT krnl::hal::mmu_unmap(void *virt_base, long page_count) {
    krnl::RESULT res;

    tb_assert(!krnl::hal::cpu_is_irq_enabled());
    assert_addr_valid((uint32_t)virt_base, page_count);
    for (long i = 0; i < page_count; i++) {
        void *virt_ptr = (void *)((uint32_t)virt_base + (i * HAL_I386_MMU_PAGE_SIZE));
        res = check_presence(virt_ptr);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
    }
    for (long i = 0; i < page_count; i++) {
        void *virt_ptr = (void *)((uint32_t)virt_base + (i * HAL_I386_MMU_PAGE_SIZE));
        long pde_index = pde_index_of(virt_ptr);
        long pte_index = pte_index_of(virt_ptr);
        write_pte(pde_index, pte_index, 0);
    }
    krnl::hal::cpu_flush_tlb();
    res = krnl::RESULT_OK;
out:
    return res;
}
void krnl::hal::mmu_scratch_map(krnl::PHYS_PTR phys_base) {
    tb_assert(!krnl::hal::cpu_is_irq_enabled());
    assert_addr_valid(phys_base.addr, 1);
    tb_assert(tb::util::is_aligned(phys_base.addr, HAL_I386_MMU_PAGE_SIZE));
    uint32_t old_pte = read_pte(HAL_I386_MMU_SCRATCH_PDE, HAL_I386_MMU_SCRATCH_PTE);
    bool should_flush = false;
    /* See if we need to invalidate old TLB ***********************************/
    if (old_pte & HAL_I386_MMU_PTE_FLAG_RW) {
        should_flush = true;
    }
    if ((old_pte & ~0xfff) != phys_base.addr) {
        should_flush = true;
    }
    /* Update the table *******************************************************/
    uint32_t pte_value = phys_base.addr | HAL_I386_MMU_PTE_FLAG_P | HAL_I386_MMU_PTE_FLAG_RW;
    write_pte(HAL_I386_MMU_SCRATCH_PDE, HAL_I386_MMU_SCRATCH_PTE, pte_value);
    if (should_flush) {
        krnl::hal::cpu_flush_tlb();
    }
}

extern int hal_i386_stack_bottom_trap;

void krnl::hal::i386_mmu_init(void) {
    /* Setup "stack bottom trap", which basically forces system to triple-fault immediately when kernel runs out of stack memory. */
    krnl::hal::mmu_unmap(&hal_i386_stack_bottom_trap, 1);
    /* Unmap the part of the kernel VM region covered by bootstrap page tables. */
    uintptr_t kernel_vm_start = (uintptr_t)krnl::hal::mmu_kernel_vm_start();
    uintptr_t kernel_vm_end = (uintptr_t)krnl::hal::mmu_kernel_vm_end();
    uintptr_t bootstrap_vm_end =
        (uintptr_t)(HAL_I386_MMU_KERNEL_PDE_START + HAL_I386_MMU_KERNEL_BOOTSTRAP_PDE_COUNT) * HAL_I386_MMU_MAX_MEMORY_PER_PDE - 1;
    if (kernel_vm_start <= kernel_vm_end && kernel_vm_start <= bootstrap_vm_end) {
        uintptr_t unmap_end = kernel_vm_end < bootstrap_vm_end ? kernel_vm_end : bootstrap_vm_end;
        krnl::hal::mmu_unmap(
            (void *)kernel_vm_start,
            (unmap_end - kernel_vm_start + 1) / HAL_I386_MMU_PAGE_SIZE);
    }
}

/******************************************************************************/

struct krnl::hal::addrspace {
    krnl::ALLOCATED_PAGE_INFO pd_alloc;
    bool is_user;
    addrspace() : pd_alloc(krnl::PHYS_PTR(0), 0), is_user(false) {
    }
};
static krnl::hal::ADDRSPACE const *s_active_addrspace;
krnl::RESULT krnl::hal::mmu_create_addrspace(krnl::hal::ADDRSPACE **addrspace_out, void *base, long page_count, bool is_user) {
    tb_assert(tb::util::is_aligned((uintptr_t)base, HAL_I386_MMU_PAGE_SIZE));
    tb_assert(0 < page_count);
    krnl::RESULT res;
    krnl::hal::ADDRSPACE *self = new (NOTHROW) krnl::hal::ADDRSPACE;
    krnl::ALLOCATED_PAGE_INFO alloc_page_info(0, 0);
    bool page_allocated = false;
    if (!self) {
        res = krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
        goto fail;
    }
    res = krnl::pmm::malloc(&alloc_page_info, 1);
    if (res != krnl::RESULT_OK) {
        goto fail;
    }
    page_allocated = true;
    uint32_t temp_pd[1024];
    for (int pde_off = 0; pde_off < HAL_I386_MMU_KERNEL_PDE_START; pde_off++) {
        temp_pd[pde_off] = is_user ? 0 : read_pde(pde_off);
    }
    for (int pde_off = HAL_I386_MMU_KERNEL_PDE_START; pde_off < HAL_I386_MMU_ENTRY_COUNT; pde_off++) {
        temp_pd[pde_off] = read_pde(pde_off);
    }
    temp_pd[1023] = alloc_page_info.base.addr | HAL_I386_MMU_PDE_FLAG_RW | HAL_I386_MMU_PDE_FLAG_P;
    krnl::phys_copy_out(alloc_page_info.base, temp_pd, sizeof(temp_pd));
    self->pd_alloc = alloc_page_info;
    self->is_user = is_user;

    *addrspace_out = self;
    res = krnl::RESULT_OK;
    goto out;
fail:
    if (page_allocated) {
        krnl::pmm::free(&alloc_page_info);
    }
    delete self;
out:
    return res;
}
void krnl::hal::mmu_delete_addrspace(krnl::hal::ADDRSPACE *self) {
    if (self == NULL) {
        return;
    }
    tb_assert(self != s_active_addrspace);
    if (self->is_user) {
        uint32_t pde_list[HAL_I386_MMU_KERNEL_PDE_START];
        krnl::phys_copy_in(pde_list, self->pd_alloc.base, sizeof(pde_list));
        for (int pde_off = 0; pde_off < HAL_I386_MMU_KERNEL_PDE_START; pde_off++) {
            uint32_t pde = pde_list[pde_off];
            if (pde & HAL_I386_MMU_PDE_FLAG_P) {
                krnl::ALLOCATED_PAGE_INFO page_table(krnl::PHYS_PTR(pde & ~0xfffu), 1);
                krnl::pmm::free(&page_table);
            }
        }
    }
    krnl::pmm::free(&self->pd_alloc);
    delete self;
}
void krnl::hal::mmu_snapshot_current_to_addrspace(krnl::hal::ADDRSPACE *self) {
    (void)self;
}
void krnl::hal::mmu_load_from_addrspace(krnl::hal::ADDRSPACE const *self) {
    krnl::hal::i386_cpu_load_cr3(self->pd_alloc.base.addr);
    s_active_addrspace = self;
}

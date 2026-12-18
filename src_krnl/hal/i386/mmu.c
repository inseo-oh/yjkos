// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include "internal.h"
#include "sections.h"
#include <kernel/hal.h>
#include <kernel/mem/pmm.h>
#include <kernel/mem/vmm.h>
#include <kernel/mem/vmm.h>
#include <kernel/phys.h>
#include <kernel/result.h>
#include <kernel/util.h>
#include <toolbox/heap.h>
#include <toolbox/heap.h>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.h>
#include <toolbox/base.h>
#include <toolbox/util.h>

long hal_mmu_page_size = HAL_I386_MMU_PAGE_SIZE;

enum {
    ENTRY_BIT_MASK = 0x3ff,

    OFFSET_BIT_OFFSET = 0,
    OFFSET_BIT_MASK = 0xfff,

    PTE_BIT_OFFSET = 12,


    PDE_BIT_OFFSET = 22,

};

static void *make_virt_addr(uint32_t pde_idx, uint32_t pte_idx, uint32_t offset) {
    return (void *)((pde_idx << PDE_BIT_OFFSET) | (pte_idx << PTE_BIT_OFFSET) | (offset << OFFSET_BIT_OFFSET));
}
static uint32_t volatile *pagedir_pd_base(void) {
    return (uint32_t volatile *)(make_virt_addr(HAL_I386_MMU_PAGEDIR_PDE, HAL_I386_MMU_PAGEDIR_PDE, 0));
}
static uint32_t volatile *pagedir_pt_base(int pde_idx) {
    return (uint32_t volatile *)(make_virt_addr(HAL_I386_MMU_PAGEDIR_PDE, pde_idx, 0));
}
static uint32_t read_pde(int pde_idx) {
    return pagedir_pd_base()[pde_idx];
}
static void write_pde(int pde_idx, uint32_t value) {
    pagedir_pd_base()[pde_idx] = value;
}
static uint32_t volatile *pte_base(int pde_idx, int pte_idx) {
    return &pagedir_pt_base(pde_idx)[pte_idx];
}
static uint32_t read_pte(int pde_idx, int pte_idx) {
    return *pte_base(pde_idx, pte_idx);
}
static void write_pte(int pde_idx, int pte_idx, uint32_t value) {
    *pte_base(pde_idx, pte_idx) = value;
}

//==============================================================================

static void *kernel_space_base(void) {
    return make_virt_addr(HAL_I386_MMU_KERNEL_PDE_START, 0, 0);
}
void *hal_mmu_scratch_map_base(void) {
    return make_virt_addr(HAL_I386_MMU_SCRATCH_PDE, HAL_I386_MMU_SCRATCH_PTE, 0);
}
static void *kernel_image_addr_end = KERNEL_VIRT_END;
void *hal_mmu_kernel_vm_start(void) {
    return kernel_image_addr_end;
}
void *hal_mmu_kernel_vm_end(void) {
    return (void *)((uint32_t)hal_mmu_scratch_map_base() - 1);
}
void *hal_mmu_kernel_space_base(void) {
    return (void *)((uintptr_t)HAL_I386_MMU_KERNEL_PDE_START * (uintptr_t)HAL_I386_MMU_MAX_MEM_PER_PDE);
}
static int pde_idx_of(void *virt_addr) {
    return ((uint32_t)virt_addr & (ENTRY_BIT_MASK << PDE_BIT_OFFSET)) >> PDE_BIT_OFFSET;
}
static int pte_idx_of(void *virt_addr) {
    return ((uint32_t)virt_addr & (ENTRY_BIT_MASK << PTE_BIT_OFFSET)) >> PTE_BIT_OFFSET;
}

static inline void assert_page_range_does_not_overflow(uint32_t range_start_addr, size_t page_count) {
    assert(0 < page_count);
    assert(!mul_will_overflow(page_count, HAL_I386_MMU_PAGE_SIZE, SIZE_MAX) && "page count overflows address size");
    assert(!add_will_overflow(range_start_addr, page_count * HAL_I386_MMU_PAGE_SIZE, SIZE_MAX) && "address range overflows");
}

static RESULT create_page_table(int pde_idx) {
    RESULT result;
    PMM_ALLOCATED_PAGE_INFO pt_alloc = {0};
    result = pmm_alloc(&pt_alloc, 1);
    if (result != RESULT_OK) {
        return result;
    }
    write_pde(pde_idx, pt_alloc.phys_base.phys_addr | HAL_I386_MMU_PDE_FLAG_P | HAL_I386_MMU_PDE_FLAG_RW | HAL_I386_MMU_PDE_FLAG_US);
    for (int i = 0; i < HAL_I386_MMU_ENTRY_COUNT; i++) {
        write_pte(pde_idx, i, 0);
    }
    // Flush TLB just to be safe
    hal_cpu_flush_tlb();
    return RESULT_OK;
}
static void map_single_page(void *virt_ptr, PHYS_PTR phys_ptr, VMM_MAP_FLAGS flags) {
    int pde_idx = pde_idx_of(virt_ptr);
    int pte_idx = pte_idx_of(virt_ptr);
    uint32_t old_pte = read_pte(pde_idx, pte_idx);
    bool should_flush = false;
    if (old_pte & HAL_I386_MMU_PTE_FLAG_P) {
        // See if we need to invalidate old TLB ================================
        if ((old_pte & HAL_I386_MMU_PTE_FLAG_RW) && !(flags & VMM_MAP_FLAG_WRITE)) {
            should_flush = true;
        }
        if ((old_pte & HAL_I386_MMU_PTE_FLAG_US) && !(flags & VMM_MAP_FLAG_USER)) {
            should_flush = true;
        }
        uint32_t old_phys_page_addr = old_pte & ~0xfff;
        if (old_phys_page_addr != phys_ptr.phys_addr) {
            should_flush = true;
        }
    }
    // Map the page ============================================================
    uint32_t new_pte = phys_ptr.phys_addr | HAL_I386_MMU_PTE_FLAG_P;
    if (flags & VMM_MAP_FLAG_WRITE) {
        new_pte |= HAL_I386_MMU_PTE_FLAG_RW;
    }
    if (flags & VMM_MAP_FLAG_USER) {
        new_pte |= HAL_I386_MMU_PTE_FLAG_US;
    }
    write_pte(pde_idx, pte_idx, new_pte);
    if (should_flush) {
        hal_cpu_flush_tlb();
    }
}
static RESULT check_page_presence(void *virt_ptr) {
    int pde_idx = pde_idx_of(virt_ptr);
    int pte_idx = pte_idx_of(virt_ptr);
    uint32_t pde = read_pde(pde_idx);
    if (!(pde & HAL_I386_MMU_PDE_FLAG_P)) {
        return RESULT_ERR_NON_PRESENT_PAGE;
    }
    uint32_t old_pte = read_pte(pde_idx, pte_idx);
    if (!(old_pte & HAL_I386_MMU_PTE_FLAG_P)) {
        return RESULT_ERR_NON_PRESENT_PAGE;
    }
    return RESULT_OK;
}
static void remap_single_page(void *virt_ptr, VMM_MAP_FLAGS flags) {
    int pde_idx = pde_idx_of(virt_ptr);
    int pte_idx = pte_idx_of(virt_ptr);
    uint32_t old_pte = read_pte(pde_idx, pte_idx);
    bool should_flush = false;
    assert(old_pte & HAL_I386_MMU_PTE_FLAG_P);
    // See if we need to invalidate old TLB ====================================
    if ((old_pte & HAL_I386_MMU_PTE_FLAG_RW) && !(flags & VMM_MAP_FLAG_WRITE)) {
        should_flush = true;
    }
    if ((old_pte & HAL_I386_MMU_PTE_FLAG_US) && !(flags & VMM_MAP_FLAG_USER)) {
        should_flush = true;
    }
    // Update the table ========================================================
    uint32_t old_phys_page_addr = old_pte & ~0xfff;
    uint32_t new_pte = old_phys_page_addr | HAL_I386_MMU_PTE_FLAG_P;
    if (flags & VMM_MAP_FLAG_WRITE) {
        new_pte |= HAL_I386_MMU_PTE_FLAG_RW;
    }
    if (flags & VMM_MAP_FLAG_USER) {
        new_pte |= HAL_I386_MMU_PTE_FLAG_US;
    }
    write_pte(pde_idx, pte_idx, new_pte);
    if (should_flush) {
        hal_cpu_flush_tlb();
    }
}
RESULT hal_mmu_check_access_and_translate(PHYS_PTR *phys_addr_out, void *virt_ptr, VMM_MAP_FLAGS flags) {
    int pde_idx = pde_idx_of(virt_ptr);
    int pte_idx = pte_idx_of(virt_ptr);
    uint32_t pde = read_pde(pde_idx);
    if (!(pde & HAL_I386_MMU_PDE_FLAG_P)) {
        return RESULT_ERR_NON_PRESENT_PAGE;
    }
    if (!(pde & HAL_I386_MMU_PDE_FLAG_RW) && (flags & VMM_MAP_FLAG_WRITE)) {
        return RESULT_ERR_ACCESS_VIOLATION;
    }
    if (!(pde & HAL_I386_MMU_PDE_FLAG_US) && (flags & VMM_MAP_FLAG_USER)) {
        return RESULT_ERR_ACCESS_VIOLATION;
    }
    uint32_t pte = read_pte(pde_idx, pte_idx);
    if (!(pte & HAL_I386_MMU_PTE_FLAG_P)) {
        return RESULT_ERR_NON_PRESENT_PAGE;
    }
    if (!(pte & HAL_I386_MMU_PTE_FLAG_RW) && (flags & VMM_MAP_FLAG_WRITE)) {
        return RESULT_ERR_ACCESS_VIOLATION;
    }
    if (!(pte & HAL_I386_MMU_PTE_FLAG_US) && (flags & VMM_MAP_FLAG_USER)) {
        return RESULT_ERR_ACCESS_VIOLATION;
    }
    phys_addr_out->phys_addr = ((pte & ~0xfff) + ((uint32_t)virt_ptr & 0xfff));
    return RESULT_OK;
}
RESULT hal_mmu_virt_to_phys(PHYS_PTR *phys_addr_out, void *virt_ptr) {
    int pde_idx = pde_idx_of(virt_ptr);
    int pte_idx = pte_idx_of(virt_ptr);
    uint32_t pde = read_pde(pde_idx);
    if (!(pde & HAL_I386_MMU_PDE_FLAG_P)) {
        return RESULT_ERR_NON_PRESENT_PAGE;
    }
    uint32_t pte = read_pte(pde_idx, pte_idx);
    if (!(pte & HAL_I386_MMU_PTE_FLAG_P)) {
        return RESULT_ERR_NON_PRESENT_PAGE;
    }
    phys_addr_out->phys_addr = ((pte & ~0xfff) + ((uint32_t)virt_ptr & 0xfff));
    return RESULT_OK;
}
RESULT hal_mmu_map(void *virt_base, PHYS_PTR phys_base, long page_count, VMM_MAP_FLAGS flags) {
    RESULT res;
    bool pt_created = false;

    assert(!hal_cpu_is_irq_enabled());
    assert_page_range_does_not_overflow((uint32_t)virt_base, page_count);
    assert_page_range_does_not_overflow(phys_base.phys_addr, page_count);
    assert(is_aligned(phys_base.phys_addr, HAL_I386_MMU_PAGE_SIZE));
    for (long i = 0; i < page_count; i++) {
        void *virt_ptr = (void *)((uint32_t)virt_base + (i * HAL_I386_MMU_PAGE_SIZE));
        long pde_idx = pde_idx_of(virt_ptr);
        uint32_t pde = read_pde(pde_idx);
        if (pde & HAL_I386_MMU_PDE_FLAG_P) {
            continue;
        }
        // Create a page table for this directory entry.
        res = create_page_table(pde_idx);
        if (res != RESULT_OK) {
            goto out;
        }
        pt_created = true;
    }
    // Map pages ===============================================================
    for (long i = 0; i < page_count; i++) {
        void *virt_ptr = (void *)((uint32_t)virt_base + (i * HAL_I386_MMU_PAGE_SIZE));
        PHYS_PTR phys_ptr = (PHYS_PTR){.phys_addr = ((uint32_t)phys_base.phys_addr + (i * HAL_I386_MMU_PAGE_SIZE))};
        map_single_page(virt_ptr, phys_ptr, flags);
    }
    res = RESULT_OK;
out:
    if (pt_created) {
        // TODO: Remove unused PD entries
    }
    return res;
}
RESULT hal_mmu_remap(void *virt_base, long page_count, VMM_MAP_FLAGS flags) {
    RESULT res;

    assert(!hal_cpu_is_irq_enabled());
    assert_page_range_does_not_overflow((uint32_t)virt_base, page_count);
    for (long i = 0; i < page_count; i++) {
        void *virt_ptr = (void *)((uint32_t)virt_base + (i * HAL_I386_MMU_PAGE_SIZE));
        res = check_page_presence(virt_ptr);
        if (res != RESULT_OK) {
            goto out;
        }
    }
    for (long i = 0; i < page_count; i++) {
        void *virt_ptr = (void *)((uint32_t)virt_base + (i * HAL_I386_MMU_PAGE_SIZE));
        remap_single_page(virt_ptr, flags);
    }
    res = RESULT_OK;
out:
    return res;
}
RESULT hal_mmu_unmap(void *virt_base, long page_count) {
    RESULT res;

    assert(!hal_cpu_is_irq_enabled());
    assert_page_range_does_not_overflow((uint32_t)virt_base, page_count);
    for (long i = 0; i < page_count; i++) {
        void *virt_ptr = (void *)((uint32_t)virt_base + (i * HAL_I386_MMU_PAGE_SIZE));
        res = check_page_presence(virt_ptr);
        if (res != RESULT_OK) {
            goto out;
        }
    }
    for (long i = 0; i < page_count; i++) {
        void *virt_ptr = (void *)((uint32_t)virt_base + (i * HAL_I386_MMU_PAGE_SIZE));
        long pde_idx = pde_idx_of(virt_ptr);
        long pte_idx = pte_idx_of(virt_ptr);
        write_pte(pde_idx, pte_idx, 0);
    }
    hal_cpu_flush_tlb();
    res = RESULT_OK;
out:
    return res;
}
void hal_mmu_scratch_map(PHYS_PTR phys_base) {
    assert(!hal_cpu_is_irq_enabled());
    assert_page_range_does_not_overflow(phys_base.phys_addr, 1);
    assert(is_aligned(phys_base.phys_addr, HAL_I386_MMU_PAGE_SIZE));
    uint32_t old_pte = read_pte(HAL_I386_MMU_SCRATCH_PDE, HAL_I386_MMU_SCRATCH_PTE);
    bool should_flush = false;
    // See if we need to invalidate old TLB ====================================
    if (old_pte & HAL_I386_MMU_PTE_FLAG_RW) {
        should_flush = true;
    }
    if ((old_pte & ~0xfff) != phys_base.phys_addr) {
        should_flush = true;
    }
    // Update the table ========================================================
    uint32_t new_pte = phys_base.phys_addr | HAL_I386_MMU_PTE_FLAG_P | HAL_I386_MMU_PTE_FLAG_RW;
    write_pte(HAL_I386_MMU_SCRATCH_PDE, HAL_I386_MMU_SCRATCH_PTE, new_pte);
    if (should_flush) {
        hal_cpu_flush_tlb();
    }
}

extern int hal_i386_stack_bottom_trap;

void hal_i386_mmu_init(void) {
    // Setup "stack bottom trap", which basically forces system to triple-fault immediately when kernel runs out of stack memory.
    hal_mmu_unmap(&hal_i386_stack_bottom_trap, 1);
    // Unmap the part of the kernel VM region covered by bootstrap page tables.
    uintptr_t kernel_vm_start = (uintptr_t)hal_mmu_kernel_vm_start();
    uintptr_t kernel_vm_end = (uintptr_t)hal_mmu_kernel_vm_end();
    uintptr_t bootstrap_vm_end =
        (uintptr_t)(HAL_I386_MMU_KERNEL_PDE_START + HAL_I386_MMU_KERNEL_BOOTSTRAP_PDE_COUNT) * HAL_I386_MMU_MAX_MEM_PER_PDE - 1;
    if (kernel_vm_start <= kernel_vm_end && kernel_vm_start <= bootstrap_vm_end) {
        uintptr_t unmap_end = kernel_vm_end < bootstrap_vm_end ? kernel_vm_end : bootstrap_vm_end;
        hal_mmu_unmap(
            (void *)kernel_vm_start,
            (unmap_end - kernel_vm_start + 1) / HAL_I386_MMU_PAGE_SIZE);
    }
}

//==============================================================================

typedef struct HAL_ADDRSPACE {
    PMM_ALLOCATED_PAGE_INFO pd_alloc;
    bool is_user;
} HAL_ADDRSPACE;
static HAL_ADDRSPACE const *s_active_addrspace;

static void hal_addrspace_destroy(HAL_ADDRSPACE *self) {
    assert(self != s_active_addrspace);
    if (self->pd_alloc.page_count == 0) return;
    if (self->is_user) {
        uint32_t pde_list[HAL_I386_MMU_KERNEL_PDE_START];
        phys_ptr_copy_to(self->pd_alloc.phys_base, pde_list, sizeof(pde_list));
        for (int pde_idx = 0; pde_idx < HAL_I386_MMU_KERNEL_PDE_START; pde_idx++) {
            uint32_t pde = pde_list[pde_idx];
            if (pde & HAL_I386_MMU_PDE_FLAG_P) {
                PMM_ALLOCATED_PAGE_INFO pt_alloc = {.phys_base = (PHYS_PTR){.phys_addr = pde & ~0xfffu}, .page_count = 1};
                pmm_allocated_page_info_release(&pt_alloc);
            }
        }
    }
    pmm_allocated_page_info_release(&self->pd_alloc);
    heap_free(self);
}

RESULT hal_mmu_create_addrspace(HAL_ADDRSPACE **addrspace_out, void *virt_base, long page_count, bool is_user) {
    assert(is_aligned((uintptr_t)virt_base, HAL_I386_MMU_PAGE_SIZE));
    assert(0 < page_count);
    RESULT res;
    uint32_t *tmp_pd = NULL;
    HAL_ADDRSPACE *self = heap_malloc(sizeof(HAL_ADDRSPACE));
    if (self == NULL) return RESULT_ERR_NOT_ENOUGH_MEM;
    self->pd_alloc = (PMM_ALLOCATED_PAGE_INFO){0};
    self->is_user = is_user;
    res = pmm_alloc(&self->pd_alloc, 1);
    if (res != RESULT_OK) goto fail;
    tmp_pd = heap_malloc(sizeof(uint32_t) * (size_t)(HAL_I386_MMU_ENTRY_COUNT));
    if (tmp_pd == NULL) { res = RESULT_ERR_NOT_ENOUGH_MEM; goto fail; }
    for (int pde_idx = 0; pde_idx < HAL_I386_MMU_KERNEL_PDE_START; pde_idx++) tmp_pd[pde_idx] = is_user ? 0 : read_pde(pde_idx);
    for (int pde_idx = HAL_I386_MMU_KERNEL_PDE_START; pde_idx < HAL_I386_MMU_ENTRY_COUNT; pde_idx++) tmp_pd[pde_idx] = read_pde(pde_idx);
    tmp_pd[1023] = self->pd_alloc.phys_base.phys_addr | HAL_I386_MMU_PDE_FLAG_RW | HAL_I386_MMU_PDE_FLAG_P;
    phys_ptr_copy_from(self->pd_alloc.phys_base, tmp_pd, HAL_I386_MMU_ENTRY_COUNT * sizeof(*tmp_pd));
    heap_free(tmp_pd);
    *addrspace_out = self;
    return RESULT_OK;
fail:
    heap_free(tmp_pd);
    hal_addrspace_destroy(self);
    return res;
}
void hal_mmu_delete_addrspace(HAL_ADDRSPACE *self) { if (self != NULL) hal_addrspace_destroy(self); }
void hal_mmu_snapshot_current_to_addrspace(HAL_ADDRSPACE *self) {
    (void)self;
}
void hal_mmu_load_from_addrspace(HAL_ADDRSPACE const *self) {
    // Load kernel PDEs into current address space, to keep them in sync.
    for (int pde_idx = HAL_I386_MMU_KERNEL_PDE_START; pde_idx < HAL_I386_MMU_SCRATCH_PDE; pde_idx++) {
        uint32_t pde = read_pde(pde_idx);
        if (pde & HAL_I386_MMU_PDE_FLAG_P) {
            PHYS_PTR pde_addr = (PHYS_PTR){.phys_addr = self->pd_alloc.phys_base.phys_addr + pde_idx * sizeof(uint32_t)};
            phys_ptr_write32(pde_addr, pde);
        }
    }
    hal_i386_cpu_load_cr3(self->pd_alloc.phys_base.phys_addr);
    s_active_addrspace = self;
}

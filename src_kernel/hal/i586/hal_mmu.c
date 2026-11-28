/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "hal_ext.h"
#include "hal_sections.h"
#include "kernel/mem.h"
#include <kernel/hal.h>
#include <kernel/kernel.h>
#include <toolbox.h>
#include <stddef.h>
#include <stdint.h>

long hal_mmu_page_size = HAL_I586_MMU_PAGE_SIZE;

#define ENTRY_BIT_MASK 0x3ff

#define OFFSET_BIT_OFFSET 0
#define OFFSET_BIT_MASK 0xfff

#define PTE_BIT_OFFSET 12
#define PTE_BIT_MASK (ENTRY_BIT_MASK << PTE_BIT_OFFSET)

#define PDE_BIT_OFFSET 22
#define PDE_BIT_MASK (ENTRY_BIT_MASK << PDE_BIT_OFFSET)

static void *make_virtual_addr(uint32_t pde, uint32_t pte, uint32_t offset) {
    return (void *)((pde << PDE_BIT_OFFSET) | (pte << PTE_BIT_OFFSET) | (offset << OFFSET_BIT_OFFSET));
}
static uint32_t volatile *pagedir_pd_base(void) {
    return make_virtual_addr(HAL_I586_MMU_PAGEDIR_PDE, HAL_I586_MMU_PAGEDIR_PDE, 0);
}
static uint32_t volatile *pagedir_pt_base(int pde_index) {
    return make_virtual_addr(HAL_I586_MMU_PAGEDIR_PDE, pde_index, 0);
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
    return make_virtual_addr(HAL_I586_MMU_KERNEL_PDE_START, 0, 0);
}
void *hal_mmu_scratch_map_base(void) {
    return make_virtual_addr(HAL_I586_MMU_SCRATCH_PDE, HAL_I586_MMU_SCRATCH_PTE, 0);
}
static void *kernel_image_addr_end = HAL_I586_KERNEL_VIRTUAL_ADDR_END;
void *hal_mmu_kernel_vm_start(void) {
    return kernel_image_addr_end;
}
void *hal_mmu_kernel_vm_end(void) {
    return (void *)((uint32_t)hal_mmu_scratch_map_base() - 1);
}
void *hal_kernel_space_base(void) {
    return (void *)((uintptr_t)HAL_I586_MMU_KERNEL_PDE_START * (uintptr_t)HAL_I586_MMU_MAX_MEMORY_PER_PDE);
}
static int pde_index_of(void *ptr) {
    return ((uint32_t)ptr & PDE_BIT_MASK) >> PDE_BIT_OFFSET;
}
static int pte_index_of(void *ptr) {
    return ((uint32_t)ptr & PTE_BIT_MASK) >> PTE_BIT_OFFSET;
}

#define assert_addr_valid(_addr, _page_count)                                                                                    \
    tb_assert(0 < (_page_count));                                                                                                  \
    tb_assert(!mul_will_overflow((size_t)(_page_count), HAL_I586_MMU_PAGE_SIZE, SIZE_MAX) && "page count overflows address size"); \
    tb_assert(!add_will_overflow(_addr, (size_t)(_page_count) * HAL_I586_MMU_PAGE_SIZE, SIZE_MAX) && "address range overflows");

static RESULT create_page_directory(int pde_index) {
    RESULT result;
    ALLOCATED_PAGE_INFO info;
    result = pmm_malloc(&info, 1);
    if (result != RESULT_OK) {
        return result;
    }
    write_pde(pde_index, info.base.addr | HAL_I586_MMU_PDE_FLAG_P | HAL_I586_MMU_PDE_FLAG_RW | HAL_I586_MMU_PDE_FLAG_US);
    hal_invlpg((void *)pte_base(pde_index, 0));
    for (int i = 0; i < HAL_I586_MMU_ENTRY_COUNT; i++) {
        write_pte(pde_index, i, 0);
    }
    /* Flush TLB just to be safe */
    for (int i = 0; i < HAL_I586_MMU_ENTRY_COUNT; i++) {
        hal_invlpg(make_virtual_addr(pde_index, i, 0));
    }
    return RESULT_OK;
}
static void map_single_page(void *virt_ptr, PHYS_PTR phys_ptr, VMM_MAP_FLAGS flags) {
    int pde_index = pde_index_of(virt_ptr);
    int pte_index = pte_index_of(virt_ptr);
    uint32_t old_pte = read_pte(pde_index, pte_index);
    bool should_flush = false;
    if (old_pte & HAL_I586_MMU_PTE_FLAG_P) {
        /* See if we need to invalidate old TLB *******************************/
        if ((old_pte & HAL_I586_MMU_PTE_FLAG_RW) && !(flags & VMM_MAP_FLAG_WRITE)) {
            should_flush = true;
        }
        if ((old_pte & HAL_I586_MMU_PTE_FLAG_US) && !(flags & VMM_MAP_FLAG_USER)) {
            should_flush = true;
        }
        uint32_t old_addr = old_pte & ~0xfff;
        if (old_addr != phys_ptr.addr) {
            should_flush = true;
        }
    }
    /* Map the page ***********************************************************/
    uint32_t pte_val = phys_ptr.addr | HAL_I586_MMU_PTE_FLAG_P;
    if (flags & VMM_MAP_FLAG_WRITE) {
        pte_val |= HAL_I586_MMU_PTE_FLAG_RW;
    }
    if (flags & VMM_MAP_FLAG_CACHE_INHIBIT) {
        pte_val |= HAL_I586_MMU_PTE_FLAG_PCD;
    }
    if (flags & VMM_MAP_FLAG_USER) {
        pte_val |= HAL_I586_MMU_PTE_FLAG_US;
    }
    write_pte(pde_index, pte_index, pte_val);
    if (should_flush) {
        hal_invlpg(virt_ptr);
    }
}
static RESULT check_presence(void *virt_ptr) {
    int pde_index = pde_index_of(virt_ptr);
    int pte_index = pte_index_of(virt_ptr);
    uint32_t pd_entry = read_pde(pde_index);
    if (!(pd_entry & HAL_I586_MMU_PDE_FLAG_P)) {
        return RESULT_ERR_NON_PRESENT_PAGE;
    }
    uint32_t old_pte = read_pte(pde_index, pte_index);
    if (!(old_pte & HAL_I586_MMU_PTE_FLAG_P)) {
        return RESULT_ERR_NON_PRESENT_PAGE;
    }
    return RESULT_OK;
}
static void remap_single_page(void *virt_ptr, VMM_MAP_FLAGS flags) {
    int pde_index = pde_index_of(virt_ptr);
    int pte_index = pte_index_of(virt_ptr);
    uint32_t old_pte = read_pte(pde_index, pte_index);
    bool should_flush = false;
    tb_assert(old_pte & HAL_I586_MMU_PTE_FLAG_P);
    /* See if we need to invalidate old TLB ***********************************/
    if ((old_pte & HAL_I586_MMU_PTE_FLAG_RW) && !(flags & VMM_MAP_FLAG_WRITE)) {
        should_flush = true;
    }
    if ((old_pte & HAL_I586_MMU_PTE_FLAG_US) && !(flags & VMM_MAP_FLAG_USER)) {
        should_flush = true;
    }
    /* Update the table *******************************************************/
    uint32_t old_addr = old_pte & ~0xfff;
    uint32_t pte_val = old_addr | HAL_I586_MMU_PTE_FLAG_P;
    if (flags & VMM_MAP_FLAG_WRITE) {
        pte_val |= HAL_I586_MMU_PTE_FLAG_RW;
    }
    if (flags & VMM_MAP_FLAG_CACHE_INHIBIT) {
        pte_val |= HAL_I586_MMU_PTE_FLAG_PCD;
    }
    if (flags & VMM_MAP_FLAG_USER) {
        pte_val |= HAL_I586_MMU_PTE_FLAG_US;
    }
    write_pte(pde_index, pte_index, pte_val);
    if (should_flush) {
        hal_invlpg(virt_ptr);
    }
}
RESULT hal_mmu_emulate(PHYS_PTR *ptr_out, void *virt_ptr, VMM_MAP_FLAGS flags) {
    int pde = pde_index_of(virt_ptr);
    int pte = pte_index_of(virt_ptr);
    uint32_t pd_entry = read_pde(pde);
    if (!(pd_entry & HAL_I586_MMU_PDE_FLAG_P)) {
        return RESULT_ERR_NON_PRESENT_PAGE;
    }
    if (!(pd_entry & HAL_I586_MMU_PDE_FLAG_RW) && (flags & VMM_MAP_FLAG_WRITE)) {
        return RESULT_ERR_ACCESS_VIOLATION;
    }
    if (!(pd_entry & HAL_I586_MMU_PDE_FLAG_US) && (flags & VMM_MAP_FLAG_USER)) {
        return RESULT_ERR_ACCESS_VIOLATION;
    }
    uint32_t pt_entry = read_pte(pde, pte);
    if (!(pt_entry & HAL_I586_MMU_PTE_FLAG_P)) {
        return RESULT_ERR_NON_PRESENT_PAGE;
    }
    if (!(pt_entry & HAL_I586_MMU_PTE_FLAG_RW) && (flags & VMM_MAP_FLAG_WRITE)) {
        return RESULT_ERR_ACCESS_VIOLATION;
    }
    if (!(pt_entry & HAL_I586_MMU_PTE_FLAG_US) && (flags & VMM_MAP_FLAG_USER)) {
        return RESULT_ERR_ACCESS_VIOLATION;
    }
    ptr_out->addr = ((pt_entry & ~0xfff) + ((uint32_t)virt_ptr & 0xfff));
    return RESULT_OK;
}
RESULT hal_mmu_virtual_to_physical(PHYS_PTR *ptr_out, void *virt_ptr) {
    int pde = pde_index_of(virt_ptr);
    int pte = pte_index_of(virt_ptr);
    uint32_t pd_entry = read_pde(pde);
    if (!(pd_entry & HAL_I586_MMU_PDE_FLAG_P)) {
        return RESULT_ERR_NON_PRESENT_PAGE;
    }
    uint32_t pt_entry = read_pte(pde, pte);
    if (!(pt_entry & HAL_I586_MMU_PTE_FLAG_P)) {
        return RESULT_ERR_NON_PRESENT_PAGE;
    }
    ptr_out->addr = ((pt_entry & ~0xfff) + ((uint32_t)virt_ptr & 0xfff));
    return RESULT_OK;
}
RESULT hal_mmu_map(void *virt_base, PHYS_PTR phys_base, long page_count, VMM_MAP_FLAGS flags) {
    RESULT res;
    bool pd_created = false;

    tb_assert(!hal_is_irq_enabled());
    assert_addr_valid((uint32_t)virt_base, page_count);
    assert_addr_valid(phys_base.addr, page_count);
    tb_assert(tb_is_aligned(phys_base.addr, HAL_I586_MMU_PAGE_SIZE));
    for (long i = 0; i < page_count; i++) {
        void *virt_ptr = (void *)((uint32_t)virt_base + (i * HAL_I586_MMU_PAGE_SIZE));
        long pde_index = pde_index_of(virt_ptr);
        uint32_t pd_entry = read_pde(pde_index);
        if (pd_entry & HAL_I586_MMU_PDE_FLAG_P) {
            continue;
        }
        /* Create new Page Directory */
        res = create_page_directory(pde_index);
        if (res != RESULT_OK) {
            goto out;
        }
        pd_created = true;
    }
    /* Map pages **************************************************************/
    for (long i = 0; i < page_count; i++) {
        void *virt_ptr = (void *)((uint32_t)virt_base + (i * HAL_I586_MMU_PAGE_SIZE));
        PHYS_PTR phys_ptr = {((uint32_t)phys_base.addr + (i * HAL_I586_MMU_PAGE_SIZE))};
        map_single_page(virt_ptr, phys_ptr, flags);
    }
    res = RESULT_OK;
out:
    if (pd_created) {
        /* TODO: Remove unused PD entries */
    }
    return res;
}
RESULT hal_mmu_remap(void *virt_base, long page_count, VMM_MAP_FLAGS flags) {
    RESULT res;

    tb_assert(!hal_is_irq_enabled());
    assert_addr_valid((uint32_t)virt_base, page_count);
    for (long i = 0; i < page_count; i++) {
        void *virt_ptr = (void *)((uint32_t)virt_base + (i * HAL_I586_MMU_PAGE_SIZE));
        res = check_presence(virt_ptr);
        if (res != RESULT_OK) {
            goto out;
        }
    }
    for (long i = 0; i < page_count; i++) {
        void *virt_ptr = (void *)((uint32_t)virt_base + (i * HAL_I586_MMU_PAGE_SIZE));
        remap_single_page(virt_ptr, flags);
    }
    res = RESULT_OK;
out:
    return res;
}
RESULT hal_mmu_unmap(void *virt_base, long page_count) {
    RESULT res;

    tb_assert(!hal_is_irq_enabled());
    assert_addr_valid((uint32_t)virt_base, page_count);
    for (long i = 0; i < page_count; i++) {
        void *virt_ptr = (void *)((uint32_t)virt_base + (i * HAL_I586_MMU_PAGE_SIZE));
        res = check_presence(virt_ptr);
        if (res != RESULT_OK) {
            goto out;
        }
    }
    for (long i = 0; i < page_count; i++) {
        void *virt_ptr = (void *)((uint32_t)virt_base + (i * HAL_I586_MMU_PAGE_SIZE));
        long pde_index = pde_index_of(virt_ptr);
        long pte_index = pte_index_of(virt_ptr);
        write_pte(pde_index, pte_index, 0);
        hal_invlpg(virt_ptr);
    }
    res = RESULT_OK;
out:
    return res;
}
void hal_mmu_scratch_map(PHYS_PTR phys_base, bool cache_inhibit) {
    tb_assert(!hal_is_irq_enabled());
    assert_addr_valid(phys_base.addr, 1);
    tb_assert(tb_is_aligned(phys_base.addr, HAL_I586_MMU_PAGE_SIZE));
    uint32_t old_pte = read_pte(HAL_I586_MMU_SCRATCH_PDE, HAL_I586_MMU_SCRATCH_PTE);
    bool should_flush = false;
    /* See if we need to invalidate old TLB ***********************************/
    if (old_pte & HAL_I586_MMU_PTE_FLAG_RW) {
        should_flush = true;
    }
    if ((old_pte & ~0xfff) != phys_base.addr) {
        should_flush = true;
    }
    /* Update the table *******************************************************/
    uint32_t pte_value = phys_base.addr | HAL_I586_MMU_PTE_FLAG_P | HAL_I586_MMU_PTE_FLAG_RW;
    if (cache_inhibit) {
        pte_value |= HAL_I586_MMU_PTE_FLAG_PCD;
    }
    write_pte(HAL_I586_MMU_SCRATCH_PDE, HAL_I586_MMU_SCRATCH_PTE, pte_value);
    if (should_flush) {
        hal_invlpg(hal_mmu_scratch_map_base());
    }
}
void hal_i586_mmu_write_protect_kernel_text(void) {
    hal_mmu_remap(
        HAL_I586__HAL_I586_KERNEL_TEXT_BEGIN,
        ((uintptr_t)HAL_I586__HAL_I586_KERNEL_TEXT_END - (uintptr_t)HAL_I586__HAL_I586_KERNEL_TEXT_BEGIN) / HAL_I586_MMU_PAGE_SIZE,
        0);
}
void hal_i586_mmu_write_protect_after_early_init(void) {
    hal_mmu_remap(
        HAL_I586__KERNEL_RO_AFTER_EARLY_INIT_BEGIN,
        ((uintptr_t)HAL_I586__KERNEL_RO_AFTER_EARLY_INIT_END - (uintptr_t)HAL_I586__KERNEL_RO_AFTER_EARLY_INIT_BEGIN) / HAL_I586_MMU_PAGE_SIZE,
        0);
}

extern int hal_i586_stack_bottom_trap;

void hal_i586_mmu_init(void) {
    /* Setup "stack bottom trap", which basically forces system to triple-fault immediately when kernel runs out of stack memory. */
    hal_mmu_unmap(&hal_i586_stack_bottom_trap, 1);
    /* Unmap kernel VM region */
    hal_mmu_unmap(
        hal_mmu_kernel_vm_start(),
        ((uint32_t)hal_mmu_kernel_vm_end() - (uint32_t)hal_mmu_kernel_vm_start() + 1) / HAL_I586_MMU_PAGE_SIZE);
}

/******************************************************************************/

typedef struct hal_addrspace {
    uint32_t *pde_list;
    long pde_count;
} HAL_ADDRSPACE;
RESULT hal_mmu_create_addrspace(HAL_ADDRSPACE **addrspace_out, void *base, long page_count, bool is_user) {
    tb_assert(tb_is_aligned((uintptr_t)base, HAL_I586_MMU_PAGE_SIZE));
    tb_assert(0 < page_count);
    RESULT res;
    HAL_ADDRSPACE *self = kmalloc(sizeof(*self));
    uint32_t *pde_list = kcalloc(sizeof(*pde_list), HAL_I586_MMU_KERNEL_PDE_START);
    if (!self || !pde_list) {
        res = RESULT_ERR_NOT_ENOUGH_MEMORY;
        goto fail;
    }
    self->pde_list = pde_list;
    self->pde_count = HAL_I586_MMU_KERNEL_PDE_START;
    if (!is_user) {
        for (int pde_off = 0; pde_off < HAL_I586_MMU_KERNEL_PDE_START; pde_off++) {
            pde_list[pde_off] = read_pde(pde_off);
        }
    }
    *addrspace_out = self;
    res = RESULT_OK;
    goto out;
fail:
    kfree(pde_list);
    kfree(self);
out:
    return res;
}
void hal_mmu_delete_addrspace(HAL_ADDRSPACE *self) {
    if (self == NULL) {
        return;
    }
    kfree(self->pde_list);
    kfree(self);
}
void hal_mmu_snapshot_current_to_addrspace(HAL_ADDRSPACE *self) {
    for (int pde_off = 0; pde_off < self->pde_count; pde_off++) {
        self->pde_list[pde_off] = read_pde(pde_off);
    }
}
void hal_mmu_load_from_addrspace(HAL_ADDRSPACE const *self) {
    for (int pde_off = 0; pde_off < self->pde_count; pde_off++) {
        write_pde(pde_off, self->pde_list[pde_off]);
    }
}
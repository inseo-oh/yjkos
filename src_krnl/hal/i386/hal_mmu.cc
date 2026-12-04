/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "hal_ext.hh"
#include "hal_sections.hh"
#include "kernel/mem.hh"
#include <kernel/hal.hh>
#include <kernel/kernel.hh>
#include <kernel/new.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox.hh>

long hal_mmu_page_size = HAL_I386_MMU_PAGE_SIZE;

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
void *hal_mmu_scratch_map_base(void) {
    return make_virtual_addr(HAL_I386_MMU_SCRATCH_PDE, HAL_I386_MMU_SCRATCH_PTE, 0);
}
static void *kernel_image_addr_end = HAL_I386_KERNEL_VIRTUAL_ADDR_END;
void *hal_mmu_kernel_vm_start(void) {
    return kernel_image_addr_end;
}
void *hal_mmu_kernel_vm_end(void) {
    return (void *)((uint32_t)hal_mmu_scratch_map_base() - 1);
}
void *hal_kernel_space_base(void) {
    return (void *)((uintptr_t)HAL_I386_MMU_KERNEL_PDE_START * (uintptr_t)HAL_I386_MMU_MAX_MEMORY_PER_PDE);
}
static int pde_index_of(void *ptr) {
    return ((uint32_t)ptr & PDE_BIT_MASK) >> PDE_BIT_OFFSET;
}
static int pte_index_of(void *ptr) {
    return ((uint32_t)ptr & PTE_BIT_MASK) >> PTE_BIT_OFFSET;
}

#define assert_addr_valid(_addr, _page_count)                                                                                      \
    tb_assert(0 < (_page_count));                                                                                                  \
    tb_assert(!mul_will_overflow((size_t)(_page_count), HAL_I386_MMU_PAGE_SIZE, SIZE_MAX) && "page count overflows address size"); \
    tb_assert(!add_will_overflow(_addr, (size_t)(_page_count) * HAL_I386_MMU_PAGE_SIZE, SIZE_MAX) && "address range overflows");

static RESULT create_page_directory(int pde_index) {
    RESULT result;
    ALLOCATED_PAGE_INFO info(0, 0);
    result = pmm_malloc(&info, 1);
    if (result != RESULT_OK) {
        return result;
    }
    write_pde(pde_index, info.base.addr | HAL_I386_MMU_PDE_FLAG_P | HAL_I386_MMU_PDE_FLAG_RW | HAL_I386_MMU_PDE_FLAG_US);
    for (int i = 0; i < HAL_I386_MMU_ENTRY_COUNT; i++) {
        write_pte(pde_index, i, 0);
    }
    /* Flush TLB just to be safe */
    hal_flush_tlb();
    return RESULT_OK;
}
static void map_single_page(void *virt_ptr, PHYS_PTR phys_ptr, VMM_MAP_FLAGS flags) {
    int pde_index = pde_index_of(virt_ptr);
    int pte_index = pte_index_of(virt_ptr);
    uint32_t old_pte = read_pte(pde_index, pte_index);
    bool should_flush = false;
    if (old_pte & HAL_I386_MMU_PTE_FLAG_P) {
        /* See if we need to invalidate old TLB *******************************/
        if ((old_pte & HAL_I386_MMU_PTE_FLAG_RW) && !(flags & VMM_MAP_FLAG_WRITE)) {
            should_flush = true;
        }
        if ((old_pte & HAL_I386_MMU_PTE_FLAG_US) && !(flags & VMM_MAP_FLAG_USER)) {
            should_flush = true;
        }
        uint32_t old_addr = old_pte & ~0xfff;
        if (old_addr != phys_ptr.addr) {
            should_flush = true;
        }
    }
    /* Map the page ***********************************************************/
    uint32_t pte_val = phys_ptr.addr | HAL_I386_MMU_PTE_FLAG_P;
    if (flags & VMM_MAP_FLAG_WRITE) {
        pte_val |= HAL_I386_MMU_PTE_FLAG_RW;
    }
    if (flags & VMM_MAP_FLAG_USER) {
        pte_val |= HAL_I386_MMU_PTE_FLAG_US;
    }
    write_pte(pde_index, pte_index, pte_val);
    if (should_flush) {
        hal_flush_tlb();
    }
}
static RESULT check_presence(void *virt_ptr) {
    int pde_index = pde_index_of(virt_ptr);
    int pte_index = pte_index_of(virt_ptr);
    uint32_t pd_entry = read_pde(pde_index);
    if (!(pd_entry & HAL_I386_MMU_PDE_FLAG_P)) {
        return RESULT_ERR_NON_PRESENT_PAGE;
    }
    uint32_t old_pte = read_pte(pde_index, pte_index);
    if (!(old_pte & HAL_I386_MMU_PTE_FLAG_P)) {
        return RESULT_ERR_NON_PRESENT_PAGE;
    }
    return RESULT_OK;
}
static void remap_single_page(void *virt_ptr, VMM_MAP_FLAGS flags) {
    int pde_index = pde_index_of(virt_ptr);
    int pte_index = pte_index_of(virt_ptr);
    uint32_t old_pte = read_pte(pde_index, pte_index);
    bool should_flush = false;
    tb_assert(old_pte & HAL_I386_MMU_PTE_FLAG_P);
    /* See if we need to invalidate old TLB ***********************************/
    if ((old_pte & HAL_I386_MMU_PTE_FLAG_RW) && !(flags & VMM_MAP_FLAG_WRITE)) {
        should_flush = true;
    }
    if ((old_pte & HAL_I386_MMU_PTE_FLAG_US) && !(flags & VMM_MAP_FLAG_USER)) {
        should_flush = true;
    }
    /* Update the table *******************************************************/
    uint32_t old_addr = old_pte & ~0xfff;
    uint32_t pte_val = old_addr | HAL_I386_MMU_PTE_FLAG_P;
    if (flags & VMM_MAP_FLAG_WRITE) {
        pte_val |= HAL_I386_MMU_PTE_FLAG_RW;
    }
    if (flags & VMM_MAP_FLAG_USER) {
        pte_val |= HAL_I386_MMU_PTE_FLAG_US;
    }
    write_pte(pde_index, pte_index, pte_val);
    if (should_flush) {
        hal_flush_tlb();
    }
}
RESULT hal_mmu_emulate(PHYS_PTR *ptr_out, void *virt_ptr, VMM_MAP_FLAGS flags) {
    int pde = pde_index_of(virt_ptr);
    int pte = pte_index_of(virt_ptr);
    uint32_t pd_entry = read_pde(pde);
    if (!(pd_entry & HAL_I386_MMU_PDE_FLAG_P)) {
        return RESULT_ERR_NON_PRESENT_PAGE;
    }
    if (!(pd_entry & HAL_I386_MMU_PDE_FLAG_RW) && (flags & VMM_MAP_FLAG_WRITE)) {
        return RESULT_ERR_ACCESS_VIOLATION;
    }
    if (!(pd_entry & HAL_I386_MMU_PDE_FLAG_US) && (flags & VMM_MAP_FLAG_USER)) {
        return RESULT_ERR_ACCESS_VIOLATION;
    }
    uint32_t pt_entry = read_pte(pde, pte);
    if (!(pt_entry & HAL_I386_MMU_PTE_FLAG_P)) {
        return RESULT_ERR_NON_PRESENT_PAGE;
    }
    if (!(pt_entry & HAL_I386_MMU_PTE_FLAG_RW) && (flags & VMM_MAP_FLAG_WRITE)) {
        return RESULT_ERR_ACCESS_VIOLATION;
    }
    if (!(pt_entry & HAL_I386_MMU_PTE_FLAG_US) && (flags & VMM_MAP_FLAG_USER)) {
        return RESULT_ERR_ACCESS_VIOLATION;
    }
    ptr_out->addr = ((pt_entry & ~0xfff) + ((uint32_t)virt_ptr & 0xfff));
    return RESULT_OK;
}
RESULT hal_mmu_virtual_to_physical(PHYS_PTR *ptr_out, void *virt_ptr) {
    int pde = pde_index_of(virt_ptr);
    int pte = pte_index_of(virt_ptr);
    uint32_t pd_entry = read_pde(pde);
    if (!(pd_entry & HAL_I386_MMU_PDE_FLAG_P)) {
        return RESULT_ERR_NON_PRESENT_PAGE;
    }
    uint32_t pt_entry = read_pte(pde, pte);
    if (!(pt_entry & HAL_I386_MMU_PTE_FLAG_P)) {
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
    tb_assert(tb_is_aligned(phys_base.addr, HAL_I386_MMU_PAGE_SIZE));
    for (long i = 0; i < page_count; i++) {
        void *virt_ptr = (void *)((uint32_t)virt_base + (i * HAL_I386_MMU_PAGE_SIZE));
        long pde_index = pde_index_of(virt_ptr);
        uint32_t pd_entry = read_pde(pde_index);
        if (pd_entry & HAL_I386_MMU_PDE_FLAG_P) {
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
        void *virt_ptr = (void *)((uint32_t)virt_base + (i * HAL_I386_MMU_PAGE_SIZE));
        PHYS_PTR phys_ptr = ((uint32_t)phys_base.addr + (i * HAL_I386_MMU_PAGE_SIZE));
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
        void *virt_ptr = (void *)((uint32_t)virt_base + (i * HAL_I386_MMU_PAGE_SIZE));
        res = check_presence(virt_ptr);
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

    tb_assert(!hal_is_irq_enabled());
    assert_addr_valid((uint32_t)virt_base, page_count);
    for (long i = 0; i < page_count; i++) {
        void *virt_ptr = (void *)((uint32_t)virt_base + (i * HAL_I386_MMU_PAGE_SIZE));
        res = check_presence(virt_ptr);
        if (res != RESULT_OK) {
            goto out;
        }
    }
    for (long i = 0; i < page_count; i++) {
        void *virt_ptr = (void *)((uint32_t)virt_base + (i * HAL_I386_MMU_PAGE_SIZE));
        long pde_index = pde_index_of(virt_ptr);
        long pte_index = pte_index_of(virt_ptr);
        write_pte(pde_index, pte_index, 0);
    }
    hal_flush_tlb();
    res = RESULT_OK;
out:
    return res;
}
void hal_mmu_scratch_map(PHYS_PTR phys_base) {
    tb_assert(!hal_is_irq_enabled());
    assert_addr_valid(phys_base.addr, 1);
    tb_assert(tb_is_aligned(phys_base.addr, HAL_I386_MMU_PAGE_SIZE));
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
        hal_flush_tlb();
    }
}

extern int hal_i386_stack_bottom_trap;

void hal_i386_mmu_init(void) {
    /* Setup "stack bottom trap", which basically forces system to triple-fault immediately when kernel runs out of stack memory. */
    hal_mmu_unmap(&hal_i386_stack_bottom_trap, 1);
    /* Unmap kernel VM region */
    hal_mmu_unmap(
        hal_mmu_kernel_vm_start(),
        ((uint32_t)hal_mmu_kernel_vm_end() - (uint32_t)hal_mmu_kernel_vm_start() + 1) / HAL_I386_MMU_PAGE_SIZE);
}

/******************************************************************************/

#define NEW_CR3_ADDRSPACE_SWITCHING_TEST
typedef struct hal_addrspace {
#ifdef NEW_CR3_ADDRSPACE_SWITCHING_TEST
    ALLOCATED_PAGE_INFO pd_alloc;
    bool is_user;
#else
    uint32_t *pde_list;
    long pde_count;
#endif
#ifdef NEW_CR3_ADDRSPACE_SWITCHING_TEST
    hal_addrspace() : pd_alloc(PHYS_PTR(0), 0), is_user(false) {
    }
#endif
} HAL_ADDRSPACE;
#ifdef NEW_CR3_ADDRSPACE_SWITCHING_TEST
static HAL_ADDRSPACE const *s_active_addrspace;
#endif
RESULT hal_mmu_create_addrspace(HAL_ADDRSPACE **addrspace_out, void *base, long page_count, bool is_user) {
    tb_assert(tb_is_aligned((uintptr_t)base, HAL_I386_MMU_PAGE_SIZE));
    tb_assert(0 < page_count);
    RESULT res;
    HAL_ADDRSPACE *self = new HAL_ADDRSPACE;
#ifdef NEW_CR3_ADDRSPACE_SWITCHING_TEST
    ALLOCATED_PAGE_INFO alloc_page_info(0, 0);
    bool page_allocated = false;
#endif
    if (!self) {
        res = RESULT_ERR_NOT_ENOUGH_MEMORY;
        goto fail;
    }
#ifdef NEW_CR3_ADDRSPACE_SWITCHING_TEST
    res = pmm_malloc(&alloc_page_info, 1);
    if (res != RESULT_OK) {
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
    pmemcpy_out(alloc_page_info.base, temp_pd, sizeof(temp_pd));
    self->pd_alloc = alloc_page_info;
    self->is_user = is_user;
#else
    uint32_t *pde_list = static_cast<uint32_t *>(kcalloc(sizeof(*pde_list), HAL_I386_MMU_KERNEL_PDE_START));
    if (!pde_list) {
        res = RESULT_ERR_NOT_ENOUGH_MEMORY;
        goto fail;
    }
    self->pde_list = pde_list;
    self->pde_count = HAL_I386_MMU_KERNEL_PDE_START;
    if (!is_user) {
        for (int pde_off = 0; pde_off < HAL_I386_MMU_KERNEL_PDE_START; pde_off++) {
            pde_list[pde_off] = read_pde(pde_off);
        }
    }
#endif

    *addrspace_out = self;
    res = RESULT_OK;
    goto out;
fail:
#ifdef NEW_CR3_ADDRSPACE_SWITCHING_TEST
    if (page_allocated) {
        pmm_free(&alloc_page_info);
    }
#else
    kfree(pde_list);
#endif
    delete self;
out:
    return res;
}
void hal_mmu_delete_addrspace(HAL_ADDRSPACE *self) {
    if (self == NULL) {
        return;
    }
#ifdef NEW_CR3_ADDRSPACE_SWITCHING_TEST
    tb_assert(self != s_active_addrspace);
    if (self->is_user) {
        uint32_t pde_list[HAL_I386_MMU_KERNEL_PDE_START];
        pmemcpy_in(pde_list, self->pd_alloc.base, sizeof(pde_list));
        for (int pde_off = 0; pde_off < HAL_I386_MMU_KERNEL_PDE_START; pde_off++) {
            uint32_t pde = pde_list[pde_off];
            if (pde & HAL_I386_MMU_PDE_FLAG_P) {
                ALLOCATED_PAGE_INFO page_table(PHYS_PTR(pde & ~0xfffu), 1);
                pmm_free(&page_table);
            }
        }
    }
    pmm_free(&self->pd_alloc);
#else
    kfree(self->pde_list);
#endif
    delete self;
}
void hal_mmu_snapshot_current_to_addrspace(HAL_ADDRSPACE *self) {
#ifdef NEW_CR3_ADDRSPACE_SWITCHING_TEST
    (void)self;
#else
    for (int pde_off = 0; pde_off < self->pde_count; pde_off++) {
        self->pde_list[pde_off] = read_pde(pde_off);
    }
#endif
}
void hal_mmu_load_from_addrspace(HAL_ADDRSPACE const *self) {
#ifdef NEW_CR3_ADDRSPACE_SWITCHING_TEST
    hal_i386_load_cr3(self->pd_alloc.base.addr);
    s_active_addrspace = self;
#else
    for (int pde_off = 0; pde_off < self->pde_count; pde_off++) {
        write_pde(pde_off, self->pde_list[pde_off]);
    }
#endif
}

// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include <kernel/hal.h>
#include <kernel/phys.h>
#include <string.h>
#include <toolbox/util.h>

void phys_ptr_copy_to(PHYS_PTR self, void *dest, long len) {
    enter_critical_section();
    PHYS_PTR src_page = (PHYS_PTR){.phys_addr = align_down(self.phys_addr, hal_mmu_page_size)};
    long offset = self.phys_addr - src_page.phys_addr;
    uint8_t *dest_byte = (uint8_t *)dest;
    long copy_len;
    for (long i = 0; i < len; dest_byte += copy_len, src_page.phys_addr += hal_mmu_page_size, i += copy_len, offset = 0) {
        copy_len = len - i;
        long max_len = hal_mmu_page_size - offset;
        if (max_len < copy_len) {
            copy_len = max_len;
        }
        hal_mmu_scratch_map(src_page);
        memcpy(dest_byte, (char *)hal_mmu_scratch_map_base() + offset, copy_len);
    }
    leave_critical_section();
}
void phys_ptr_copy_from(PHYS_PTR self, void const *src, long len) {
    enter_critical_section();
    PHYS_PTR dest_page = (PHYS_PTR){.phys_addr = align_down(self.phys_addr, hal_mmu_page_size)};
    long offset = self.phys_addr - dest_page.phys_addr;
    uint8_t const *src_byte = (uint8_t const *)src;
    long copy_len;
    for (long i = 0; i < len; src_byte += copy_len, dest_page.phys_addr += hal_mmu_page_size, i += copy_len, offset = 0) {
        long max_len = hal_mmu_page_size - offset;
        copy_len = len - i;
        if (max_len < copy_len) {
            copy_len = max_len;
        }
        hal_mmu_scratch_map(dest_page);
        memcpy((char *)hal_mmu_scratch_map_base() + offset, src_byte, copy_len);
    }
    leave_critical_section();
}
void phys_ptr_set(PHYS_PTR self, int byte, long len) {
    enter_critical_section();
    PHYS_PTR dest_page = (PHYS_PTR){.phys_addr = align_down(self.phys_addr, hal_mmu_page_size)};
    long offset = self.phys_addr - dest_page.phys_addr;
    long copy_len;
    for (long i = 0; i < len; dest_page.phys_addr += hal_mmu_page_size, i += copy_len, offset = 0) {
        long max_len = hal_mmu_page_size - offset;
        copy_len = len - i;
        if (max_len < copy_len) {
            copy_len = max_len;
        }
        hal_mmu_scratch_map(dest_page);
        memset((char *)hal_mmu_scratch_map_base() + offset, byte, copy_len);
    }
    leave_critical_section();
}
uint8_t phys_ptr_read8(PHYS_PTR self) {
    uint8_t result;
    phys_ptr_copy_to(self, &result, sizeof(result));
    return result;
}
uint16_t phys_ptr_read16(PHYS_PTR self) {
    uint16_t result;
    phys_ptr_copy_to(self, &result, sizeof(result));
    return result;
}
uint32_t phys_ptr_read32(PHYS_PTR self) {
    uint32_t result;
    phys_ptr_copy_to(self, &result, sizeof(result));
    return result;
}
void phys_ptr_write8(PHYS_PTR self, uint8_t val) {
    phys_ptr_copy_from(self, &val, sizeof(val));
}
void phys_ptr_write16(PHYS_PTR self, uint16_t val) {
    phys_ptr_copy_from(self, &val, sizeof(val));
}
void phys_ptr_write32(PHYS_PTR self, uint32_t val) {
    phys_ptr_copy_from(self, &val, sizeof(val));
}
void phys_ptr_copy_from_phys(PHYS_PTR self, PHYS_PTR src, long len) {
    for (long i = 0; i < len; i++) {
        PHYS_PTR dest_ptr = (PHYS_PTR){.phys_addr = self.phys_addr + i};
        PHYS_PTR src_ptr = (PHYS_PTR){.phys_addr = src.phys_addr + i};
        phys_ptr_write8(dest_ptr, phys_ptr_read8(src_ptr));
    }
}

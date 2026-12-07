/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <kernel/hal.hh>
#include <kernel/phys.hh>
#include <toolbox/memory.hh>
#include <toolbox/util.hh>

void krnl::phys_copy_in(void *dest, krnl::PHYS_PTR src, long len) {
    enter_critical_section();
    krnl::PHYS_PTR src_page = tb::util::align_down(src.addr, krnl::hal::mmu_page_size);
    long offset = src.addr - src_page.addr;
    uint8_t *dest_byte = static_cast<uint8_t *>(dest);
    long copy_len;
    for (long i = 0; i < len; dest_byte += copy_len, src_page.addr += krnl::hal::mmu_page_size, i += copy_len, offset = 0) {
        copy_len = len - i;
        long max_len = krnl::hal::mmu_page_size - offset;
        if (max_len < copy_len) {
            copy_len = max_len;
        }
        krnl::hal::mmu_scratch_map(src_page);
        tb::memory::copy(dest_byte, (char *)krnl::hal::mmu_scratch_map_base() + offset, copy_len);
    }
    leave_critical_section();
}
void krnl::phys_copy_out(krnl::PHYS_PTR dest, void const *src, long len) {
    enter_critical_section();
    krnl::PHYS_PTR dest_page = tb::util::align_down(dest.addr, krnl::hal::mmu_page_size);
    long offset = dest.addr - dest_page.addr;
    uint8_t const *src_byte = static_cast<uint8_t const *>(src);
    long copy_len;
    for (long i = 0; i < len; src_byte += copy_len, dest_page.addr += krnl::hal::mmu_page_size, i += copy_len, offset = 0) {
        long max_len = krnl::hal::mmu_page_size - offset;
        copy_len = len - i;
        if (max_len < copy_len) {
            copy_len = max_len;
        }
        krnl::hal::mmu_scratch_map(dest_page);
        tb::memory::copy((char *)krnl::hal::mmu_scratch_map_base() + offset, src_byte, copy_len);
    }
    leave_critical_section();
}
void krnl::phys_set(krnl::PHYS_PTR dest, int byte, long len) {
    enter_critical_section();
    krnl::PHYS_PTR dest_page = tb::util::align_down(dest.addr, krnl::hal::mmu_page_size);
    long offset = dest.addr - dest_page.addr;
    long copy_len;
    for (long i = 0; i < len; dest_page.addr += krnl::hal::mmu_page_size, i += copy_len, offset = 0) {
        long max_len = krnl::hal::mmu_page_size - offset;
        copy_len = len - i;
        if (max_len < copy_len) {
            copy_len = max_len;
        }
        krnl::hal::mmu_scratch_map(dest_page);
        tb::memory::set((char *)krnl::hal::mmu_scratch_map_base() + offset, byte, copy_len);
    }
    leave_critical_section();
}
uint8_t krnl::phys_read8(krnl::PHYS_PTR at) {
    uint8_t result;
    krnl::phys_copy_in(&result, at, sizeof(result));
    return result;
}
uint16_t krnl::phys_read16(krnl::PHYS_PTR at) {
    uint16_t result;
    krnl::phys_copy_in(&result, at, sizeof(result));
    return result;
}
uint32_t krnl::phys_read32(krnl::PHYS_PTR at) {
    uint32_t result;
    krnl::phys_copy_in(&result, at, sizeof(result));
    return result;
}
void krnl::phys_write8(krnl::PHYS_PTR to, uint8_t val) {
    krnl::phys_copy_out(to, &val, sizeof(val));
}
void krnl::phys_write16(krnl::PHYS_PTR to, uint16_t val) {
    krnl::phys_copy_out(to, &val, sizeof(val));
}
void krnl::phys_write32(krnl::PHYS_PTR to, uint32_t val) {
    krnl::phys_copy_out(to, &val, sizeof(val));
}
void krnl::phys_copy(krnl::PHYS_PTR dest, krnl::PHYS_PTR src, long len) {
    for (long i = 0; i < len; i++) {
        krnl::PHYS_PTR dest_ptr = dest.addr + i;
        krnl::PHYS_PTR src_ptr = src.addr + i;
        krnl::phys_write8(dest_ptr, krnl::phys_read8(src_ptr));
    }
}

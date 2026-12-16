/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <kernel/hal.hh>
#include <kernel/phys.hh>
#include <toolbox/memory.hh>
#include <toolbox/util.hh>

void krnl::PHYS_PTR::copy_to(void *dest, long len) const {
    enter_critical_section();
    krnl::PHYS_PTR src_page = tb::align_down(this->phys_addr, krnl::hal::mmu_page_size);
    long offset = this->phys_addr - src_page.phys_addr;
    uint8_t *dest_byte = static_cast<uint8_t *>(dest);
    long copy_len;
    for (long i = 0; i < len; dest_byte += copy_len, src_page.phys_addr += krnl::hal::mmu_page_size, i += copy_len, offset = 0) {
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
void krnl::PHYS_PTR::copy_from(void const *src, long len) const {
    enter_critical_section();
    krnl::PHYS_PTR dest_page = tb::align_down(this->phys_addr, krnl::hal::mmu_page_size);
    long offset = this->phys_addr - dest_page.phys_addr;
    uint8_t const *src_byte = static_cast<uint8_t const *>(src);
    long copy_len;
    for (long i = 0; i < len; src_byte += copy_len, dest_page.phys_addr += krnl::hal::mmu_page_size, i += copy_len, offset = 0) {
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
void krnl::PHYS_PTR::set(int byte, long len) const {
    enter_critical_section();
    krnl::PHYS_PTR dest_page = tb::align_down(this->phys_addr, krnl::hal::mmu_page_size);
    long offset = this->phys_addr - dest_page.phys_addr;
    long copy_len;
    for (long i = 0; i < len; dest_page.phys_addr += krnl::hal::mmu_page_size, i += copy_len, offset = 0) {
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
uint8_t krnl::PHYS_PTR::read8() const {
    uint8_t result;
    this->copy_to(&result, sizeof(result));
    return result;
}
uint16_t krnl::PHYS_PTR::read16() const {
    uint16_t result;
    this->copy_to(&result, sizeof(result));
    return result;
}
uint32_t krnl::PHYS_PTR::read32() const {
    uint32_t result;
    this->copy_to(&result, sizeof(result));
    return result;
}
void krnl::PHYS_PTR::write8(uint8_t val) const {
    this->copy_from(&val, sizeof(val));
}
void krnl::PHYS_PTR::write16(uint16_t val) const {
    this->copy_from(&val, sizeof(val));
}
void krnl::PHYS_PTR::write32(uint32_t val) const {
    this->copy_from(&val, sizeof(val));
}
void krnl::PHYS_PTR::copy_from_phys(krnl::PHYS_PTR src, long len) const {
    for (long i = 0; i < len; i++) {
        krnl::PHYS_PTR dest_ptr = this->phys_addr + i;
        krnl::PHYS_PTR src_ptr = src.phys_addr + i;
        dest_ptr.write8(src_ptr.read8());
    }
}

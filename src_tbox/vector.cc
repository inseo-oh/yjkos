/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <kernel/result.hh>
#include <limits.h>
#include <new.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.hh>
#include <toolbox/base.hh>
#include <toolbox/memory.hh>
#include <vector.hh>

tb::detail::VECTOR::VECTOR() : data(NULL), len(0), capacity(0) {}
tb::detail::VECTOR::VECTOR(void *data, long len) : data(data), len(len), capacity(len) {
}
tb::detail::VECTOR::~VECTOR() {
    ::operator delete[](this->data);
}

krnl::RESULT tb::detail::VECTOR::insert(void const *ptr, long insert_index, long item_size) {
    tb_assert(ptr != NULL);
    tb_assert(0 <= insert_index && insert_index <= this->len);
    tb_assert(0 < item_size);
    if (this->len == LONG_MAX) {
        return krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
    }
    long new_len = this->len + 1;
    long new_capacity = this->capacity;
    void *new_list = this->data;
    if (new_len > this->capacity) {
        if (new_capacity == 0) {
            new_capacity = 1;
        }
        while (new_capacity < new_len) {
            if (new_capacity > LONG_MAX / 2) {
                new_capacity = new_len;
                break;
            }
            new_capacity *= 2;
        }
        if (new_capacity > LONG_MAX / item_size) {
            return krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
        }
        uint8_t *new_data = new (NOTHROW) uint8_t[new_capacity * item_size];
        if (new_data == NULL) {
            return krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
        }
        if (this->data != NULL) {
            tb::memory::copy(new_data, this->data, this->len * item_size);
            ::operator delete[](this->data);
        }
        new_list = new_data;
    }
    for (long i = this->len; insert_index < i; i--) {
        long src_pos = (i - 1) * item_size;
        long dest_pos = i * item_size;
        tb::memory::copy(&((uint8_t *)new_list)[dest_pos], &((uint8_t const *)new_list)[src_pos], item_size);
    }
    tb::memory::copy(&((uint8_t *)new_list)[insert_index * item_size], ptr, item_size);
    this->len = new_len;
    this->data = new_list;
    this->capacity = new_capacity;
    return krnl::RESULT_OK;
}

void tb::detail::VECTOR::remove_by_index(long index, long item_size) {
    tb_assert(0 <= index && index < this->len);
    for (long i = index + 1; i < this->len; i++) {
        long src_pos = i * item_size;
        long dest_pos = (i - 1) * item_size;
        tb::memory::copy(&((uint8_t *)this->data)[dest_pos], &((uint8_t const *)this->data)[src_pos], item_size);
    }
    this->len--;
}
void tb::detail::VECTOR::remove_by_item(void const *ptr, long item_size) {
    tb_assert(0 < item_size);
    tb_assert(0 < this->len);
    tb_assert(this->data != NULL);
    tb_assert(ptr != NULL);

    uintptr_t item_addr = (uintptr_t)ptr;
    uintptr_t data_addr = (uintptr_t)this->data;
    tb_assert(data_addr <= item_addr);

    uintptr_t offset = item_addr - data_addr;
    tb_assert(offset % (uintptr_t)item_size == 0);
    uintptr_t item_idx = offset / (uintptr_t)item_size;
    tb_assert(item_idx < (uintptr_t)this->len);

    this->remove_by_index((long)item_idx, item_size);
}
krnl::RESULT tb::detail::VECTOR::push(void const *ptr, long item_size) {
    tb_assert(ptr != NULL);
    return this->insert(ptr, this->len, item_size);
}
void tb::detail::VECTOR::pop(long item_size) {
    tb_assert(0 < this->len);
    return this->remove_by_index(this->len - 1, item_size);
}

// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <toolbox/assert.h>
#include <toolbox/heap.h>
#include <vector.h>

static void *get_data(void *data_slot) {
    void *data;
    memcpy(&data, data_slot, sizeof(data));
    return data;
}

static void set_data(void *data_slot, void *data) {
    memcpy(data_slot, &data, sizeof(data));
}

RESULT vector_insert_impl(void *data_slot, long *len, long *capacity, void const *item, long index, size_t item_size) {
    void *data = get_data(data_slot);
    assert(item != NULL);
    assert(0 <= index && index <= *len);
    assert(item_size != 0);
    if (*len == LONG_MAX) {
        return RESULT_ERR_NOT_ENOUGH_MEM;
    }
    long new_len = *len + 1;
    long new_capacity = *capacity;
    if (new_len > new_capacity) {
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
        if (new_capacity > LONG_MAX / (long)item_size) {
            return RESULT_ERR_NOT_ENOUGH_MEM;
        }
        void *new_data = heap_malloc((size_t)new_capacity * item_size);
        if (new_data == NULL) {
            return RESULT_ERR_NOT_ENOUGH_MEM;
        }
        if (data != NULL) {
            memcpy(new_data, data, (size_t)*len * item_size);
            heap_free(data);
        }
        data = new_data;
    }
    for (long i = *len; index < i; i--) {
        size_t src = (size_t)(i - 1) * item_size;
        size_t dst = (size_t)i * item_size;
        memcpy((uint8_t *)data + dst, (uint8_t const *)data + src, item_size);
    }
    memcpy((uint8_t *)data + (size_t)index * item_size, item, item_size);
    *len = new_len;
    *capacity = new_capacity;
    set_data(data_slot, data);
    return RESULT_OK;
}

void vector_remove_by_idx_impl(void *data_slot, long *len, long index, size_t item_size) {
    void *data = get_data(data_slot);
    assert(0 <= index && index < *len);
    for (long i = index + 1; i < *len; i++) {
        size_t src = (size_t)i * item_size;
        size_t dst = (size_t)(i - 1) * item_size;
        memcpy((uint8_t *)data + dst, (uint8_t const *)data + src, item_size);
    }
    (*len)--;
}

void vector_remove_by_item_impl(void *data_slot, long *len, void const *item, size_t item_size) {
    void *data = get_data(data_slot);
    assert(item_size != 0 && *len > 0 && data != NULL && item != NULL);
    uintptr_t data_addr = (uintptr_t)data;
    uintptr_t item_addr = (uintptr_t)item;
    assert(data_addr <= item_addr);
    uintptr_t offset = item_addr - data_addr;
    assert(item_size != 0 && offset % item_size == 0);
    uintptr_t index = offset / item_size;
    assert(index < (uintptr_t)*len);
    vector_remove_by_idx_impl(data_slot, len, (long)index, item_size);
}

void vector_pop_impl(void *data_slot, long *len, size_t item_size) {
    assert(*len > 0);
    vector_remove_by_idx_impl(data_slot, len, *len - 1, item_size);
}

void vector_clear_impl(void *data_slot, long *len, long *capacity) {
    heap_free(get_data(data_slot));
    set_data(data_slot, NULL);
    *len = 0;
    *capacity = 0;
}

void vector_move_to_impl(void *src_data_slot, long *src_len, long *src_capacity, void *dest_data_slot, long *dest_len, long *dest_capacity) {
    if (src_data_slot == dest_data_slot) {
        return;
    }
    vector_clear_impl(dest_data_slot, dest_len, dest_capacity);
    set_data(dest_data_slot, get_data(src_data_slot));
    *dest_len = *src_len;
    *dest_capacity = *src_capacity;
    set_data(src_data_slot, NULL);
    *src_len = 0;
    *src_capacity = 0;
}

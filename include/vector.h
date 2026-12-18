// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once

#include <kernel/result.h>
#include <stddef.h>

#define VECTOR(T)      \
    struct {           \
        T *data;       \
        long len;      \
        long capacity; \
    }

RESULT vector_insert_impl(void *data_slot, long *len, long *capacity, void const *item, long index, size_t item_size);
void vector_remove_by_idx_impl(void *data_slot, long *len, long index, size_t item_size);
void vector_remove_by_item_impl(void *data_slot, long *len, void const *item, size_t item_size);
void vector_pop_impl(void *data_slot, long *len, size_t item_size);
void vector_clear_impl(void *data_slot, long *len, long *capacity);
void vector_move_to_impl(void *src_data_slot, long *src_len, long *src_capacity, void *dest_data_slot, long *dest_len, long *dest_capacity);

#define vector_insert(vector, item, index) vector_insert_impl(&(vector)->data, &(vector)->len, &(vector)->capacity, (item), (index), sizeof(*(vector)->data))
#define vector_remove_by_idx(vector, index) vector_remove_by_idx_impl(&(vector)->data, &(vector)->len, (index), sizeof(*(vector)->data))
#define vector_remove_by_item(vector, item) vector_remove_by_item_impl(&(vector)->data, &(vector)->len, (item), sizeof(*(vector)->data))
#define vector_push(vector, item) vector_insert((vector), (item), (vector)->len)
#define vector_pop(vector) vector_pop_impl(&(vector)->data, &(vector)->len, sizeof(*(vector)->data))
#define vector_clear(vector) vector_clear_impl(&(vector)->data, &(vector)->len, &(vector)->capacity)
#define vector_move_to(vector, dest) vector_move_to_impl(&(vector)->data, &(vector)->len, &(vector)->capacity, &(dest)->data, &(dest)->len, &(dest)->capacity)

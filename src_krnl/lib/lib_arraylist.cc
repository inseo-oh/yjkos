/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <kernel/kernel.hh>
#include <toolbox.hh>
#include <kernel/mem.hh>
#include <stdint.h>

void remove_from_arraylist__(void *ptr, void *list, long *list_len, long item_size) {
    long item_idx = ((uintptr_t)ptr - (uintptr_t)list) / item_size;
    for (long i = item_idx + 1; i < *list_len; i++) {
        long src_pos = i * item_size;
        long dest_pos = (i - 1) * item_size;
        tb_memcpy(&((uint8_t *)list)[dest_pos], &((uint8_t const *)list)[src_pos], item_size);
    }
    (*list_len)--;
}
void *insert_into_arraylist__(void *ptr, long insert_idx, void *list, long *list_len, long item_size) {
    void *new_list = krealloc_array(list, item_size, *list_len + 1);
    if (new_list == NULL) {
        return NULL;
    }
    for (long i = *list_len; insert_idx < i; i--) {
        long src_pos = (i - 1) * item_size;
        long dest_pos = i * item_size;
        tb_memcpy(&((uint8_t *)new_list)[dest_pos], &((uint8_t const *)new_list)[src_pos], item_size);
    }
    tb_memcpy(&((uint8_t *)new_list)[insert_idx * item_size], ptr, item_size);
    (*list_len)++;
    return new_list;
}

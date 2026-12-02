/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <kernel/hal.hh>
#include <kernel/kernel.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox.hh>

typedef struct {
    HANDLE_TYPE type;
    HANDLE handle;
    void *data;
} HANDLE_SLOT;

static const HANDLE_TYPE EMPTY_OBJECT_TYPE = "Empty object";
static HANDLE_SLOT *s_slots;
static long s_slots_len;

static HANDLE_SLOT *get_empty_slot(void) {
    enter_critical_section();
    HANDLE_SLOT *res_slot;
    HANDLE_SLOT *new_slots;
    HANDLE_SLOT *new_slot;
    for (long i = 0; i < s_slots_len; i++) {
        if (s_slots->type == EMPTY_OBJECT_TYPE) {
            res_slot = &s_slots[i];
            goto out;
        }
    }
    new_slots = static_cast<HANDLE_SLOT *>(krealloc_array(s_slots, sizeof(*new_slots), s_slots_len + 1));
    if (new_slots == NULL) {
        /* TODO: Try to find other usable slots before returning NULL */
        res_slot = NULL;
        goto out;
    }
    s_slots = new_slots;
    s_slots_len++;
    new_slot = &s_slots[s_slots_len - 1];
    new_slot->type = EMPTY_OBJECT_TYPE;
    res_slot = &s_slots[s_slots_len - 1];
out:
    leave_critical_section();
    return res_slot;
}
static HANDLE_SLOT *get_slot_by_handle(HANDLE handle) {
    enter_critical_section();
    HANDLE_SLOT *res_slot = NULL;
    for (long i = 0; i < s_slots_len; i++) {
        if (s_slots[i].handle == handle) {
            res_slot = &s_slots[i];
            break;
        }
    }
    leave_critical_section();
    return res_slot;
}

RESULT handles_alloc(HANDLE *handle_out, HANDLE_TYPE type, void *data) {
    HANDLE_SLOT *slot = get_empty_slot();
    if (slot == NULL) {
        return RESULT_ERR_NOT_ENOUGH_MEMORY;
    }
    slot->handle = ((uint32_t)(uintptr_t)slot) & ~0xf0000000;
    slot->type = type;
    slot->data = data;
    *handle_out = slot->handle;
    return RESULT_OK;
}
void handles_free(HANDLE handle) {
    HANDLE_SLOT *slot = get_slot_by_handle(handle);
    if (slot == NULL) {
        tb_printf("There is no such HANDLE %0lx", (long)handle);
        return;
    }
    slot->type = EMPTY_OBJECT_TYPE;
    slot->data = NULL;
}
HANDLE_TYPE handles_type_of(HANDLE handle) {
    HANDLE_SLOT *slot = get_slot_by_handle(handle);
    return slot->type;
}
void *handles_get(HANDLE handle) {
    HANDLE_SLOT *slot = get_slot_by_handle(handle);
    return slot->data;
}
void handles_show(void) {
    enter_critical_section();
    tb_printf("# Handles information\n");
    for (long i = 0; i < s_slots_len; i++) {
        HANDLE_SLOT const *slot = &s_slots[i];
        tb_printf(
            "[Slot %ld] Handle %08lx, Data %08lx, Type %s\n",
            i, (long)slot->handle, (long)(uintptr_t)slot->data, slot->type);
    }
    leave_critical_section();
}
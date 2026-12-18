// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include <kernel/hal.h>
#include <kernel/handles.h>
#include <kernel/msg.h>
#include <kernel/result.h>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.h>
#include <toolbox/base.h>
#include <string.h>
#include <vector.h>

static MSG msg = {.prefix_ = "handles"};

typedef struct HANDLE_SLOT {
    HANDLE_TYPE handle_type;
    void *payload;
    uint32_t generation;
    bool allocated : 1;
    bool retired : 1;
} HANDLE_SLOT;

enum {
    HANDLE_IDX_BITS = 16,
    HANDLE_IDX_MASK = 0xffffu,
    HANDLE_GENERATION_MAX = 0x7fffu
};

static const long handle_slot_limit = 0xffffL;

static const HANDLE_TYPE EMPTY_OBJ_TYPE = "Empty object";
static VECTOR(HANDLE_SLOT) s_slots = {0};
static HANDLE make_handle(long slot_idx, uint32_t generation) {
    uint32_t encoded_idx = (uint32_t)(slot_idx) + 1;
    uint32_t encoded_handle = (generation << HANDLE_IDX_BITS) | encoded_idx;
    return (HANDLE)(encoded_handle);
}

static HANDLE_SLOT *get_slot_by_handle(HANDLE handle) {
    uint32_t encoded_handle = (uint32_t)(handle);
    uint32_t encoded_idx = encoded_handle & HANDLE_IDX_MASK;
    uint32_t generation = encoded_handle >> HANDLE_IDX_BITS;
    if (handle <= 0 || encoded_idx == 0 || generation == 0) {
        return NULL;
    }
    long slot_idx = (long)(encoded_idx - 1);
    if (s_slots.len <= slot_idx) {
        return NULL;
    }
    HANDLE_SLOT *slot = &s_slots.data[slot_idx];
    if (!slot->allocated || slot->generation != generation) {
        return NULL;
    }
    return slot;
}

RESULT handle_alloc(HANDLE *handle_out, HANDLE_TYPE handle_type, void *payload) {
    assert(handle_out != NULL);
    enter_critical_section();

    long slot_idx = -1;
    for (long i = 0; i < s_slots.len; i++) {
        if (!s_slots.data[i].allocated && !s_slots.data[i].retired) {
            slot_idx = i;
            break;
        }
    }

    if (slot_idx == -1) {
        if (handle_slot_limit <= s_slots.len) {
            leave_critical_section();
            return RESULT_ERR_NOT_ENOUGH_MEM;
        }

        HANDLE_SLOT new_slot;
        memset(&new_slot, 0, sizeof(new_slot));
        new_slot.handle_type = EMPTY_OBJ_TYPE;
        new_slot.generation = 1;
        RESULT res = vector_push(&(s_slots), &new_slot);
        if (res != RESULT_OK) {
            leave_critical_section();
            return res;
        }
        slot_idx = s_slots.len - 1;
    }

    HANDLE_SLOT *slot = &s_slots.data[slot_idx];
    slot->handle_type = handle_type;
    slot->payload = payload;
    slot->allocated = true;
    *handle_out = make_handle(slot_idx, slot->generation);
    leave_critical_section();
    return RESULT_OK;
}
void handle_free(HANDLE handle) {
    enter_critical_section();
    HANDLE_SLOT *slot = get_slot_by_handle(handle);
    if (slot == NULL) {
        leave_critical_section();
        msg("There is no such HANDLE %0lx", (long)handle);
        return;
    }
    slot->allocated = false;
    slot->handle_type = EMPTY_OBJ_TYPE;
    slot->payload = NULL;
    if (slot->generation == HANDLE_GENERATION_MAX) {
        slot->retired = true;
    } else {
        slot->generation++;
    }
    leave_critical_section();
}
HANDLE_TYPE handle_type_of(HANDLE handle) {
    enter_critical_section();
    HANDLE_SLOT *slot = get_slot_by_handle(handle);
    HANDLE_TYPE handle_type = slot == NULL ? NULL : slot->handle_type;
    leave_critical_section();
    return handle_type;
}
void *handle_get_data(HANDLE handle) {
    enter_critical_section();
    HANDLE_SLOT *slot = get_slot_by_handle(handle);
    void *payload = slot == NULL ? NULL : slot->payload;
    leave_critical_section();
    return payload;
}
void handles_show(void) {
    enter_critical_section();
    printf("# Handles information\n");
    for (long i = 0; i < s_slots.len; i++) {
        HANDLE_SLOT const *slot = &s_slots.data[i];
        HANDLE handle = slot->allocated ? make_handle(i, slot->generation) : 0;
        printf(
            "[Slot %ld] Handle %08lx, Data %08lx, Type %s\n",
            i, (long)handle, (long)(uintptr_t)slot->payload, slot->handle_type);
    }
    leave_critical_section();
}

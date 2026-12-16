/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <kernel/hal.hh>
#include <kernel/handles.hh>
#include <kernel/msg.hh>
#include <kernel/result.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.hh>
#include <toolbox/base.hh>
#include <toolbox/memory.hh>
#include <vector.hh>

static krnl::MSG msg("handles");

struct HANDLE_SLOT {
    krnl::HANDLE_TYPE handle_type;
    void *payload;
    uint32_t generation;
    bool allocated : 1;
    bool retired : 1;
};

enum {
    HANDLE_IDX_BITS = 16,
    HANDLE_IDX_MASK = 0xffffu,
    HANDLE_GENERATION_MAX = 0x7fffu
};

static const long handle_slot_limit = 0xffffL;

static const krnl::HANDLE_TYPE EMPTY_OBJ_TYPE = "Empty object";
static tb::VECTOR<HANDLE_SLOT> s_slots;

static krnl::HANDLE make_handle(long slot_idx, uint32_t generation) {
    uint32_t encoded_idx = static_cast<uint32_t>(slot_idx) + 1;
    uint32_t encoded_handle = (generation << HANDLE_IDX_BITS) | encoded_idx;
    return static_cast<krnl::HANDLE>(encoded_handle);
}

static HANDLE_SLOT *get_slot_by_handle(krnl::HANDLE handle) {
    uint32_t encoded_handle = static_cast<uint32_t>(handle);
    uint32_t encoded_idx = encoded_handle & HANDLE_IDX_MASK;
    uint32_t generation = encoded_handle >> HANDLE_IDX_BITS;
    if (handle <= 0 || encoded_idx == 0 || generation == 0) {
        return NULL;
    }
    long slot_idx = static_cast<long>(encoded_idx - 1);
    if (s_slots.len() <= slot_idx) {
        return NULL;
    }
    HANDLE_SLOT *slot = &s_slots[slot_idx];
    if (!slot->allocated || slot->generation != generation) {
        return NULL;
    }
    return slot;
}

krnl::RESULT krnl::handle_alloc(krnl::HANDLE *handle_out, krnl::HANDLE_TYPE handle_type, void *payload) {
    tb_assert(handle_out != NULL);
    enter_critical_section();

    long slot_idx = -1;
    for (long i = 0; i < s_slots.len(); i++) {
        if (!s_slots[i].allocated && !s_slots[i].retired) {
            slot_idx = i;
            break;
        }
    }

    if (slot_idx == -1) {
        if (handle_slot_limit <= s_slots.len()) {
            leave_critical_section();
            return krnl::RESULT_ERR_NOT_ENOUGH_MEM;
        }

        HANDLE_SLOT new_slot;
        tb::memory::set(&new_slot, 0, sizeof(new_slot));
        new_slot.handle_type = EMPTY_OBJ_TYPE;
        new_slot.generation = 1;
        krnl::RESULT res = s_slots.push(&new_slot);
        if (res != krnl::RESULT_OK) {
            leave_critical_section();
            return res;
        }
        slot_idx = s_slots.len() - 1;
    }

    HANDLE_SLOT *slot = &s_slots[slot_idx];
    slot->handle_type = handle_type;
    slot->payload = payload;
    slot->allocated = true;
    *handle_out = make_handle(slot_idx, slot->generation);
    leave_critical_section();
    return krnl::RESULT_OK;
}
void krnl::handle_free(krnl::HANDLE handle) {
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
krnl::HANDLE_TYPE krnl::handle_type_of(krnl::HANDLE handle) {
    enter_critical_section();
    HANDLE_SLOT *slot = get_slot_by_handle(handle);
    krnl::HANDLE_TYPE handle_type = slot == NULL ? NULL : slot->handle_type;
    leave_critical_section();
    return handle_type;
}
void *krnl::handle_get_data(krnl::HANDLE handle) {
    enter_critical_section();
    HANDLE_SLOT *slot = get_slot_by_handle(handle);
    void *payload = slot == NULL ? NULL : slot->payload;
    leave_critical_section();
    return payload;
}
void krnl::handles_show(void) {
    enter_critical_section();
    tb_printf("# Handles information\n");
    for (long i = 0; i < s_slots.len(); i++) {
        HANDLE_SLOT const *slot = &s_slots[i];
        krnl::HANDLE handle = slot->allocated ? make_handle(i, slot->generation) : 0;
        tb_printf(
            "[Slot %ld] Handle %08lx, Data %08lx, Type %s\n",
            i, (long)handle, (long)(uintptr_t)slot->payload, slot->handle_type);
    }
    leave_critical_section();
}

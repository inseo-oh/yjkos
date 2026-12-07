/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <kernel/hal.hh>
#include <kernel/result.hh>
#include <kernel/handles.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.hh>
#include <toolbox/base.hh>
#include <toolbox/memory.hh>
#include <vector.hh>

typedef struct {
    krnl::HANDLE_TYPE type;
    void *data;
    uint32_t generation;
    bool allocated : 1;
    bool retired : 1;
} HANDLE_SLOT;

static const int handle_index_bits = 16;
static const unsigned int handle_index_mask = 0xffffu;
static const unsigned int handle_generation_max = 0x7fffu;
static const long handle_slot_limit = 0xffffL;

static const krnl::HANDLE_TYPE EMPTY_OBJECT_TYPE = "Empty object";
static tb::VECTOR<HANDLE_SLOT> s_slots;

static krnl::HANDLE make_handle(long slot_index, uint32_t generation) {
    uint32_t encoded_index = static_cast<uint32_t>(slot_index) + 1;
    uint32_t encoded_handle = (generation << handle_index_bits) | encoded_index;
    return static_cast<krnl::HANDLE>(encoded_handle);
}

static HANDLE_SLOT *get_slot_by_handle(krnl::HANDLE handle) {
    enter_critical_section();
    uint32_t encoded_handle = static_cast<uint32_t>(handle);
    uint32_t encoded_index = encoded_handle & handle_index_mask;
    uint32_t generation = encoded_handle >> handle_index_bits;
    if (handle <= 0 || encoded_index == 0 || generation == 0) {
        return NULL;
    }
    long slot_index = static_cast<long>(encoded_index - 1);
    if (s_slots.len() <= slot_index) {
        return NULL;
    }
    HANDLE_SLOT *slot = &s_slots[slot_index];
    if (!slot->allocated || slot->generation != generation) {
        return NULL;
    }
    leave_critical_section();
    return slot;
}

krnl::RESULT krnl::handle_alloc(krnl::HANDLE *handle_out, krnl::HANDLE_TYPE type, void *data) {
    tb_assert(handle_out != NULL);
    enter_critical_section();

    long slot_index = -1;
    for (long i = 0; i < s_slots.len(); i++) {
        if (!s_slots[i].allocated && !s_slots[i].retired) {
            slot_index = i;
            break;
        }
    }

    if (slot_index == -1) {
        if (handle_slot_limit <= s_slots.len()) {
            leave_critical_section();
            return krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
        }

        HANDLE_SLOT new_slot;
        tb::memory::set(&new_slot, 0, sizeof(new_slot));
        new_slot.type = EMPTY_OBJECT_TYPE;
        new_slot.generation = 1;
        krnl::RESULT res = s_slots.push(&new_slot);
        if (res != krnl::RESULT_OK) {
            leave_critical_section();
            return res;
        }
        slot_index = s_slots.len() - 1;
    }

    HANDLE_SLOT *slot = &s_slots[slot_index];
    slot->type = type;
    slot->data = data;
    slot->allocated = true;
    *handle_out = make_handle(slot_index, slot->generation);
    leave_critical_section();
    return krnl::RESULT_OK;
}
void krnl::handle_free(krnl::HANDLE handle) {
    enter_critical_section();
    HANDLE_SLOT *slot = get_slot_by_handle(handle);
    if (slot == NULL) {
        leave_critical_section();
        tb_printf("There is no such krnl::HANDLE %0lx", (long)handle);
        return;
    }
    slot->allocated = false;
    slot->type = EMPTY_OBJECT_TYPE;
    slot->data = NULL;
    if (slot->generation == handle_generation_max) {
        slot->retired = true;
    } else {
        slot->generation++;
    }
    leave_critical_section();
}
krnl::HANDLE_TYPE krnl::handle_type_of(krnl::HANDLE handle) {
    enter_critical_section();
    HANDLE_SLOT *slot = get_slot_by_handle(handle);
    krnl::HANDLE_TYPE type = slot == NULL ? NULL : slot->type;
    leave_critical_section();
    return type;
}
void *krnl::handle_get(krnl::HANDLE handle) {
    enter_critical_section();
    HANDLE_SLOT *slot = get_slot_by_handle(handle);
    void *data = slot == NULL ? NULL : slot->data;
    leave_critical_section();
    return data;
}
void krnl::handles_show(void) {
    enter_critical_section();
    tb_printf("# Handles information\n");
    for (long i = 0; i < s_slots.len(); i++) {
        HANDLE_SLOT const *slot = &s_slots[i];
        krnl::HANDLE handle = slot->allocated ? make_handle(i, slot->generation) : 0;
        tb_printf(
            "[Slot %ld] Handle %08lx, Data %08lx, Type %s\n",
            i, (long)handle, (long)(uintptr_t)slot->data, slot->type);
    }
    leave_critical_section();
}

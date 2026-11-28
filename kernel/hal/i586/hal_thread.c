/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "hal_ext.h"
#include <kernel/hal.h>
#include <kernel/kernel.h>
#include <kernel/lib.h>
#include <stddef.h>
#include <stdint.h>

struct hal_thread {
    uint8_t esp0_stack[HAL_I586_ESP0_STACK_SIZE] __attribute__((aligned(16)));
    void *saved_esp;
    bool restore_with_iret;
};

/*
 * This stack layout is specifically designed to allow sharing most of code
 * between normal(RET) and usermode enter(IRET) variant.
 *
 * NOTE 1) IRET_ values are ignored on normal RET variant.
 * NOTE 2) IRET expects in this order: EIP, CS, EFLAGS, ESP, SS.
 *         But since we can't do RET with that layout, we swap EIP and IRET_SS
 *         before starting IRET.
 */
enum {
    STACK_IDX_EDI,           /* +00                            BOTTOM */
    STACK_IDX_ESI,           /* +04                                   */
    STACK_IDX_EBX,           /* +08                                   */
    STACK_IDX_EBP,           /* +12                                   */
    STACK_IDX_IRET_SS,       /* +16 <-- IRET pop start                */
    STACK_IDX_IRET_CS,       /* +28                                   */
    STACK_IDX_EFLAGS,        /* +24                                   */
    STACK_IDX_IRET_ESP,      /* +20                                   */
    STACK_IDX_EIP,           /* +32 <-- Where RET pops / IRET pop end */
    STACK_IDX_MAIN_RET_ADDR, /* +36                                   */
    STACK_IDX_MAIN_ARG0,     /* +40                                   */
    STACK_IDX_PAD0,          /* +44                                   */
    STACK_IDX_PAD1,          /* +48                                   */
    STACK_IDX_PAD2,          /* +52                                   */
    STACK_ITEM_COUNT,
};
#define STACK_MIN_SIZE (STACK_ITEM_COUNT * sizeof(uint32_t))

static void exit_callback(void) {
    while (1)
        ;
}

RESULT hal_thread_create(HAL_THREAD **thread_out, uint32_t *init_stack_base, long init_stack_size, void (*entry)(void *), void *data, bool is_user) {
    HAL_THREAD *thread = kmalloc(sizeof(*thread));
    if (thread == NULL) {
        return RESULT_ERR_NOT_ENOUGH_MEMORY;
    }
    if (init_stack_base == NULL) {
        /* Special case for boot thread: It already has stack */
        kassert(init_stack_size == 0);
        *thread_out = thread;
        return RESULT_OK;
    }
    /* Now we initialize the stack ********************************************/
    kassert(init_stack_base != NULL);
    kassert(0 <= init_stack_size);
    kassert(init_stack_size % sizeof(uint32_t) == 0);

    uint32_t *stack_top = (uint32_t *)align_down((size_t)init_stack_base + init_stack_size, 16);
    uint32_t *stack_bottom = stack_top - STACK_ITEM_COUNT;
    /* Make sure the initial context fits in the allocated stack. */
    kassert((size_t)init_stack_base <= (size_t)stack_bottom);

    stack_bottom[STACK_IDX_EDI] = 0;
    stack_bottom[STACK_IDX_ESI] = 0;
    stack_bottom[STACK_IDX_EBX] = 0;
    stack_bottom[STACK_IDX_EBP] = 0;
    stack_bottom[STACK_IDX_IRET_SS] = is_user ? hal_i586_gdt_user_ds : hal_i586_gdt_kernel_ds;
    stack_bottom[STACK_IDX_IRET_ESP] = (uint32_t)stack_top;
    stack_bottom[STACK_IDX_EFLAGS] = HAL_I586_EFLAGS_IF;
    stack_bottom[STACK_IDX_IRET_CS] = is_user ? hal_i586_gdt_user_cs : hal_i586_gdt_kernel_cs;
    stack_bottom[STACK_IDX_EIP] = (uint32_t)entry;
    stack_bottom[STACK_IDX_MAIN_RET_ADDR] = (uint32_t)exit_callback;
    stack_bottom[STACK_IDX_MAIN_ARG0] = (uint32_t)data;
    kprintf("stack_bottom[STACK_IDX_MAIN_ARG0]    =%llx\n", (long long)stack_bottom[STACK_IDX_MAIN_ARG0]);
    kprintf("stack_bottom[STACK_IDX_MAIN_RET_ADDR]=%llx\n", (long long)stack_bottom[STACK_IDX_MAIN_RET_ADDR]);
    kprintf("stack_bottom[STACK_IDX_IRET_SS]      =%llx\n", (long long)stack_bottom[STACK_IDX_IRET_SS]);
    kprintf("stack_bottom[STACK_IDX_IRET_ESP]     =%llx\n", (long long)stack_bottom[STACK_IDX_IRET_ESP]);
    kprintf("stack_bottom[STACK_IDX_EFLAGS]       =%llx\n", (long long)stack_bottom[STACK_IDX_EFLAGS]);
    kprintf("stack_bottom[STACK_IDX_IRET_CS]      =%llx\n", (long long)stack_bottom[STACK_IDX_IRET_CS]);
    kprintf("stack_bottom[STACK_IDX_EIP]          =%llx\n", (long long)stack_bottom[STACK_IDX_EIP]);
    thread->saved_esp = stack_bottom;
    thread->restore_with_iret = is_user;
    *thread_out = thread;
    return RESULT_OK;
}
void hal_thread_delete(HAL_THREAD *thread) {
    kfree(thread);
}

void hal_i586_context_switch(void **old_stack_ptr, void *new_stack_ptr, uint32_t restore_with_iret);
void hal_i586_context_switch_iret(void **old_stack_ptr, void *new_stack_ptr, uint32_t restore_with_iret);

void hal_thread_switch(HAL_THREAD *from, HAL_THREAD *to) {
    kassert(from);
    kassert(to);
    hal_i586_gdt_set_esp0(to->esp0_stack);
    void **from_saved_esp = &from->saved_esp;
    void *to_saved_esp = to->saved_esp;
    bool restore_with_iret = to->restore_with_iret;
    if (restore_with_iret) {
        to->restore_with_iret = false;
    }
    hal_i586_context_switch(from_saved_esp, to_saved_esp, restore_with_iret);
}

/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "internal.hh"
#include <kernel/hal.hh>
#include <kernel/kernel.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox.hh>

struct krnl::hal::thread_context {
    uint8_t esp0_stack[HAL_I386_ESP0_STACK_SIZE] __attribute__((aligned(16)));
    void *saved_esp;
    bool restore_with_iret;
};

static bool s_first_context_switch_logged;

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
    STACK_ITEM_COUNT
};
#define STACK_MIN_SIZE (STACK_ITEM_COUNT * sizeof(uint32_t))

static void exit_callback(void) {
    while (1)
        ;
}

krnl::RESULT krnl::hal::thread::create(krnl::hal::THREAD **thread_out, uint32_t *init_stack_base, long init_stack_size, void (*entry)(void *), void *data, bool is_user) {
    krnl::hal::THREAD *thread = new (NOTHROW) krnl::hal::THREAD;
    if (thread == NULL) {
        return krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
    }
    if (init_stack_base == NULL) {
        /* Special case for boot thread: It already has stack */
        tb_assert(init_stack_size == 0);
        *thread_out = thread;
        return krnl::RESULT_OK;
    }
    /* Now we initialize the stack ********************************************/
    tb_assert(init_stack_base != NULL);
    tb_assert(0 <= init_stack_size);
    tb_assert(init_stack_size % sizeof(uint32_t) == 0);

    uint32_t *stack_top = (uint32_t *)tb::util::align_down((size_t)init_stack_base + init_stack_size, 16);
    uint32_t *stack_bottom = stack_top - STACK_ITEM_COUNT;
    /* Make sure the initial context fits in the allocated stack. */
    tb_assert((size_t)init_stack_base <= (size_t)stack_bottom);

    stack_bottom[STACK_IDX_EDI] = 0;
    stack_bottom[STACK_IDX_ESI] = 0;
    stack_bottom[STACK_IDX_EBX] = 0;
    stack_bottom[STACK_IDX_EBP] = 0;
    stack_bottom[STACK_IDX_IRET_SS] = is_user ? hal_i386_gdt_user_ds : krnl::hal::i386::gdt::kernel_ds;
    stack_bottom[STACK_IDX_IRET_ESP] = (uint32_t)stack_top;
    stack_bottom[STACK_IDX_EFLAGS] = HAL_I386_EFLAGS_IF;
    stack_bottom[STACK_IDX_IRET_CS] = is_user ? krnl::hal::i386::gdt::user_cs : krnl::hal::i386::gdt::kernel_cs;
    stack_bottom[STACK_IDX_EIP] = (uint32_t)entry;
    stack_bottom[STACK_IDX_MAIN_RET_ADDR] = (uint32_t)exit_callback;
    stack_bottom[STACK_IDX_MAIN_ARG0] = (uint32_t)data;
    thread->saved_esp = stack_bottom;
    thread->restore_with_iret = is_user;
    *thread_out = thread;
    return krnl::RESULT_OK;
}
void krnl::hal::thread::destroy(krnl::hal::THREAD *self) {
    delete self;
}

extern "C" void hal_i386_context_switch(void **old_stack_ptr, void *new_stack_ptr, uint32_t restore_with_iret);

void krnl::hal::thread::switch_to(krnl::hal::THREAD *from, krnl::hal::THREAD *to) {
    tb_assert(from);
    tb_assert(to);
    krnl::hal::i386::gdt::set_esp0(to->esp0_stack);
    void **from_saved_esp = &from->saved_esp;
    void *to_saved_esp = to->saved_esp;
    bool restore_with_iret = to->restore_with_iret;
    if (restore_with_iret) {
        to->restore_with_iret = false;
    }
    if (!s_first_context_switch_logged) {
        tb_printf("HAL thread switch: entering first context.\n");
        s_first_context_switch_logged = true;
    }
    hal_i386_context_switch(from_saved_esp, to_saved_esp, restore_with_iret);
}

/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <kernel/hal.hh>
#include <kernel/tasks/mutex.hh>
#include <kernel/tasks/sched.hh>
#include <stddef.h>
#include <toolbox/assert.hh>
#include <toolbox/base.hh>
#include <toolbox/memory.hh>

static inline bool atomic_exchange_bool(volatile bool *ptr, bool value) {
    __asm__ volatile(
        "xchgb %0, %1"
        : "+q"(value), "+m"(*ptr)
        :
        : "memory");

    return value;
}
static inline void atomic_store_bool(volatile bool *ptr, bool value) {
    __asm__ volatile(
        "movb %1, %0"
        : "=m"(*ptr)
        : "q"(value)
        : "memory");
}

bool krnl::MUTEX::try_lock(tb::SOURCE_LOCATION loc) {
    enter_critical_section();
    if (atomic_exchange_bool(&this->locked, true)) {
        leave_critical_section();
        return false;
    }
    tb::memory::copy(&this->lock_source, &loc, sizeof(this->lock_source));
    leave_critical_section();
    return true;
}

void krnl::MUTEX::lock(tb::SOURCE_LOCATION loc) {
    enter_critical_section();
    if (!this->try_lock(loc)) {
        krnl::sched::wait_mutex(*this, loc);
        tb_assert(this->locked);
    }
    leave_critical_section();
}

void krnl::MUTEX::unlock(void) {
    this->lock_source.file_name = NULL;
    this->lock_source.func_name = NULL;
    this->lock_source.line = 0;
    atomic_store_bool(&this->locked, false);
}

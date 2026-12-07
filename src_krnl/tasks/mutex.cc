/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <kernel/hal.hh>
#include <kernel/tasks/mutex.hh>
#include <kernel/tasks/sched.hh>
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

bool __mutex_try_lock(MUTEX *self, tb::SOURCE_LOCATION loc) {
    enter_critical_section();
    if (atomic_exchange_bool(&self->locked, true)) {
        leave_critical_section();
        return false;
    }
    tb::memory::copy(&self->lock_source, &loc, sizeof(self->lock_source));
    leave_critical_section();
    return true;
}

void __mutex_lock(MUTEX *self, tb::SOURCE_LOCATION loc) {
    enter_critical_section();
    if (!__mutex_try_lock(self, loc)) {
        krnl::sched::wait_mutex(self, &loc);
        tb_assert(self->locked);
    }
    leave_critical_section();
}

void mutex_unlock(MUTEX *self) {
    self->lock_source.file_name = NULL;
    self->lock_source.func_name = NULL;
    self->lock_source.line = 0;
    atomic_store_bool(&self->locked, false);
}

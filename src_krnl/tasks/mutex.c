// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include <kernel/hal.h>
#include <kernel/tasks/mutex.h>
#include <kernel/tasks/sched.h>
#include <stddef.h>
#include <toolbox/assert.h>
#include <toolbox/base.h>
#include <string.h>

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

bool mutex_try_lock_impl(MUTEX *self, SRC_LOC loc) {
    enter_critical_section();
    if (atomic_exchange_bool(&self->locked, true)) {
        leave_critical_section();
        return false;
    }
    memcpy(&self->lock_loc, &loc, sizeof(self->lock_loc));
    leave_critical_section();
    return true;
}

void mutex_lock_impl(MUTEX *self, SRC_LOC loc) {
    enter_critical_section();
    if (!mutex_try_lock_impl(self, loc)) {
        sched_wait_mutex(self, &loc);
        assert(self->locked);
    }
    leave_critical_section();
}

void mutex_unlock(MUTEX *self) {
    self->lock_loc.file_name = NULL;
    self->lock_loc.func_name = NULL;
    self->lock_loc.line = 0;
    atomic_store_bool(&self->locked, false);
}
bool mutex_is_locked(MUTEX const *self) {
    return self->locked;
}

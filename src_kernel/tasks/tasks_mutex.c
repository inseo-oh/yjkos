/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <kernel/hal.h>
#include <kernel/kernel.h>
#include <toolbox.h>
#include <kernel/mem.h>
#include <kernel/tasks.h>
#include <stdatomic.h>

bool __mutex_try_lock(MUTEX *self, TB_SOURCE_LOCATION loc) {
    enter_critical_section();
    bool expected = false;
    if (!atomic_compare_exchange_strong_explicit(&self->locked, &expected, true, memory_order_acquire, memory_order_relaxed)) {
        leave_critical_section();
        return false;
    }
    tb_memcpy(&self->lock_source, &loc, sizeof(self->lock_source));
    leave_critical_section();
    return true;
}

void __mutex_lock(MUTEX *self, TB_SOURCE_LOCATION loc) {
    enter_critical_section();
    if (!__mutex_try_lock(self, loc)) {
        sched_wait_mutex(self, &loc);
        tb_assert(self->locked);
    }
    leave_critical_section();
}

void mutex_unlock(MUTEX *self) {
    self->lock_source.file_name = NULL;
    self->lock_source.func_name = NULL;
    self->lock_source.line = 0;
    atomic_store_explicit(&self->locked, false, memory_order_release);
}

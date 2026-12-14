/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef INCLUDE_KERNEL_TASKS_MUTEX_HH__
#define INCLUDE_KERNEL_TASKS_MUTEX_HH__
#include <stdbool.h>
#include <toolbox/srcloc.hh>
#include <toolbox/util.hh>

namespace krnl {

/**
 * Mutex that protects a shared resource.
 * @note Initialize the mutex to zero before use.
 */
struct MUTEX {
    bool locked;                     /**< Whether the mutex is locked. */
    tb::SOURCE_LOCATION lock_source; /**< Source location that most recently acquired the mutex. */

    /**
     * Attempts to acquire the mutex without waiting.
     * @param loc Source location of the lock attempt.
     * @return true if this call acquired the mutex; false if it was already locked.
     */
    bool try_lock(tb::SOURCE_LOCATION loc);

    /**
     * Acquires the mutex, suspending the current thread until it is available.
     * @param loc Source location of the lock attempt.
     */
    void lock(tb::SOURCE_LOCATION loc);

    /** Releases the mutex. */
    void unlock(void);

    /** @return true if the mutex is locked; otherwise, false. */
    bool is_locked(void) const {
        return this->locked;
    }
};

} // namespace krnl

/**
 * Attempts to acquire `self` without waiting and records the call site.
 * @return true if this call acquired the mutex; false if it was already locked.
 */
#define mutex_try_lock(self) ((self)->try_lock(tb_source_location()))

/** Acquires `self`, waiting until it becomes available, and records the call site. */
#define mutex_lock(self) ((self)->lock(tb_source_location()))

#endif

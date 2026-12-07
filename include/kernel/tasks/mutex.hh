/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef INCLUDE_KERNEL_TASKS_MUTEX_HH__
#define INCLUDE_KERNEL_TASKS_MUTEX_HH__
#include <stdbool.h>
#include <toolbox/base.hh>
#include <toolbox/util.hh>

/**
 * Mutex that protects a shared resource.
 * @note Initialize the mutex to zero before use.
 */
typedef struct {
    bool locked;                     /**< Whether the mutex is locked. */
    tb::SOURCE_LOCATION lock_source; /**< Source location that most recently acquired the mutex. */
} MUTEX;

/**
 * Attempts to acquire a mutex without waiting.
 * @param self Mutex to acquire.
 * @param loc Source location of the lock attempt.
 * @return true if this call acquired the mutex; false if it was already locked.
 */
bool __mutex_try_lock(MUTEX *self, tb::SOURCE_LOCATION loc);

/**
 * Acquires a mutex, suspending the current thread until the mutex is available.
 * @param self Mutex to acquire.
 * @param loc Source location of the lock attempt.
 */
void __mutex_lock(MUTEX *self, tb::SOURCE_LOCATION loc);

/**
 * Releases a mutex.
 * @param self Mutex to release.
 */
void mutex_unlock(MUTEX *self);

/**
 * Attempts to acquire `self` without waiting and records the call site.
 * @return true if this call acquired the mutex; false if it was already locked.
 */
#define mutex_try_lock(self) __mutex_try_lock(self, tb_source_location())

/** Acquires `self`, waiting until it becomes available, and records the call site. */
#define mutex_lock(self) __mutex_lock(self, tb_source_location())

#endif

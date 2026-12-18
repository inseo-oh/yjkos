// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once
#include <stdbool.h>
#include <toolbox/srcloc.h>
#include <toolbox/util.h>

typedef struct MUTEX {
    bool locked;
    SRC_LOC lock_loc;


} MUTEX;

bool mutex_try_lock_impl(MUTEX *self, SRC_LOC loc);
void mutex_lock_impl(MUTEX *self, SRC_LOC loc);
void mutex_unlock(MUTEX *self);
bool mutex_is_locked(MUTEX const *self);

#define mutex_try_lock(self) mutex_try_lock_impl((self), src_loc())
#define mutex_lock(self) mutex_lock_impl((self), src_loc())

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

struct MUTEX {
    bool locked;
    tb::SRC_LOC lock_loc;

    bool try_lock(tb::SRC_LOC loc);

    void lock(tb::SRC_LOC loc);

    void unlock(void);

    bool is_locked(void) const {
        return this->locked;
    }
};

} // namespace krnl

#define mutex_try_lock(self) ((self)->try_lock(tb_src_loc()))

#define mutex_lock(self) ((self)->lock(tb_src_loc()))

#endif

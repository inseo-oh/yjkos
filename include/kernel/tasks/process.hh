/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef INCLUDE_KERNEL_TASKS_PROCESS_HH__
#define INCLUDE_KERNEL_TASKS_PROCESS_HH__
#include <kernel/mem/vmm.hh>

namespace krnl {

struct PROCESS {
    krnl::VMM_ADDRSPACE *addrspace;
    long priority;

    PROCESS(krnl::VMM_ADDRSPACE &addrspace, long priority)
        : addrspace(&addrspace), priority(priority), ref_count(1) {}

    static krnl::RESULT create(PROCESS **process_out, bool is_user);

    ~PROCESS();

    PROCESS *acquire_ref(void);

    void release_ref(void);

    long get_ref_count(void) const {
        return this->ref_count;
    }

private:
    long ref_count;

    PROCESS(PROCESS const &);
    PROCESS &operator=(PROCESS const &);
};

} // namespace krnl

#endif

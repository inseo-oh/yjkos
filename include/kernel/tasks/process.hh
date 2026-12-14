/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef INCLUDE_KERNEL_TASKS_PROCESS_HH__
#define INCLUDE_KERNEL_TASKS_PROCESS_HH__
#include <kernel/mem/vmm.hh>

namespace krnl {

/**
 * A process groups threads that share an address space and scheduling priority.
 * Processes use reference counting; the process is destroyed when its reference count reaches zero.
 */
struct PROCESS {
    krnl::VMM_ADDRSPACE *addrspace; /**< Address space owned by a user process, or a non-owning reference to the kernel address space. */
    long priority;                  /**< Scheduling priority. Lower values indicate higher priority. */

    /**
     * Creates a process with one initial reference.
     * @param addrspace Address space owned by this process or shared with the kernel.
     * @param priority Scheduling priority.
     */
    PROCESS(krnl::VMM_ADDRSPACE &addrspace, long priority)
        : addrspace(&addrspace), priority(priority), ref_count(1) {}

    /**
     * Creates a process with an address space.
     * @param process_out Output parameter that receives the new process.
     *                    The value is undefined if the operation fails.
     * @param is_user Whether to create a user process. Kernel processes use the shared kernel address space.
     * @return krnl::RESULT_OK on success; otherwise, an error code.
     */
    static krnl::RESULT create(PROCESS **process_out, bool is_user);

    /** Releases the address space if this process owns it. */
    ~PROCESS();

    /**
     * Increments the reference count inside a critical section.
     * @return This process.
     */
    PROCESS *ref(void);

    /** Decrements the reference count and destroys the process when it reaches zero. */
    void unref(void);

    /** @return Number of references to this process. */
    long reference_count(void) const {
        return this->ref_count;
    }

private:
    long ref_count; /**< Number of references to the process. */

    PROCESS(PROCESS const &);
    PROCESS &operator=(PROCESS const &);
};

} // namespace krnl

#endif

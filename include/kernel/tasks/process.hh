/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef INCLUDE_KERNEL_TASKS_PROCESS_HH__
#define INCLUDE_KERNEL_TASKS_PROCESS_HH__
#include <kernel/mem/vmm.hh>

/**
 * A process groups threads that share an address space and scheduling priority.
 * Processes use reference counting; the process is destroyed when its reference count reaches zero.
 */
typedef struct {
    krnl::VMM_ADDRSPACE *addrspace; /**< Address space owned by a user process, or a non-owning reference to the kernel address space. */
    long priority;                  /**< Scheduling priority. Lower values indicate higher priority. */
    long ref_count;                 /**< Number of references to the process. */
} PROCESS;

namespace krnl {

namespace process {

/**
 * Creates a process with an address space.
 * @param process_out Output parameter that receives the new process.
 *                    The value is undefined if the operation fails.
 * @param is_user Whether to create a user process. Kernel processes use the shared kernel address space.
 * @return krnl::RESULT_OK on success; otherwise, an error code.
 */
krnl::RESULT create(PROCESS **process_out, bool is_user);
/**
 * Increments a process's reference count.
 * @param self Process to reference. A NULL pointer is ignored.
 * @return `self`, or NULL if `self` is NULL.
 */
PROCESS *ref(PROCESS *self);
/**
 * Decrements a process's reference count and destroys it when the count reaches zero.
 * @param self Process to release. A NULL pointer is ignored.
 */
void unref(PROCESS *self);

} // namespace process

} // namespace krnl
#endif

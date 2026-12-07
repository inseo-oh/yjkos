/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef INCLUDE_KERNEL_ELFLOAD_HH__
#define INCLUDE_KERNEL_ELFLOAD_HH__
#include <kernel/mem/vmm.hh>

namespace krnl {

#ifdef YJKERNEL_SOURCE
/** Loads an ELF executable into an address space. */
RESULT elfload(void **entrypoint_out, void const *program, long program_len, VMM_ADDRSPACE *addrspace);
#endif

} // namespace krnl

#endif

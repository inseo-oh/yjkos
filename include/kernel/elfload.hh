// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once
#include <kernel/mem/vmm.hh>

namespace krnl {

#ifdef YJKERNEL_SOURCE
RESULT elfload(void **entrypoint_out, void const *program, long program_len, vmm::ADDRSPACE *addrspace);
#endif

} // namespace krnl

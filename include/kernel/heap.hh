// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once
#include <kernel/result.hh>

namespace krnl {

#ifdef YJKERNEL_SOURCE
RESULT heap_expand(void);
void heap_show(void);
#endif

} // namespace krnl

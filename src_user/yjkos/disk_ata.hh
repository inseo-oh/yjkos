// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once
#include <kernel/result.hh>
#include <stddef.h>
#include <stdint.h>

namespace u {

namespace disk_ata {

void init(void);
void check_and_handle_irqs(void);

} // namespace disk_ata

} // namespace u

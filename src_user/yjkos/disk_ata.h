// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once
#include <kernel/result.h>
#include <stddef.h>
#include <stdint.h>

void disk_ata_init(void);
void disk_ata_check_and_handle_irqs(void);

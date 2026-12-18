// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once
#include "disk.h"
#include "fs.h"
#include <kernel/result.h>

RESULT fat_mount(FS **fs_out, DISK_PARTITION *partition);

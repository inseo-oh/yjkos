// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once
#include "disk.hh"
#include "fs.hh"
#include <kernel/result.hh>

namespace u {

namespace fat {

krnl::RESULT mount(u::fs::FS **fs_out, u::disk::PARTITION &partition);

} // namespace fat

} // namespace u

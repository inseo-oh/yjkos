// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once

namespace krnl {

enum VMM_MAP_FLAGS {
    VMM_MAP_FLAG_NONE = 0,
    VMM_MAP_FLAG_WRITE = 1 << 0,
    VMM_MAP_FLAG_USER = 1 << 1
};

static inline VMM_MAP_FLAGS operator|(VMM_MAP_FLAGS a, VMM_MAP_FLAGS b) {
    return static_cast<VMM_MAP_FLAGS>(static_cast<unsigned int>(a) | static_cast<unsigned int>(b));
}
static inline VMM_MAP_FLAGS operator|=(VMM_MAP_FLAGS &a, VMM_MAP_FLAGS b) {
    return a = a | b;
}

} // namespace krnl

/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef INCLUDE_KERNEL_MEM_VMMFLAG_HH__
#define INCLUDE_KERNEL_MEM_VMMFLAG_HH__

namespace krnl {

/** Permissions and caching options for a virtual memory mapping. */
typedef enum {
    VMM_MAP_FLAG_NONE = 0,
    VMM_MAP_FLAG_WRITE = 1 << 0,
    VMM_MAP_FLAG_USER = 1 << 1
} VMM_MAP_FLAGS;

static inline VMM_MAP_FLAGS operator|(VMM_MAP_FLAGS a, VMM_MAP_FLAGS b) {
    return static_cast<VMM_MAP_FLAGS>(static_cast<unsigned int>(a) | static_cast<unsigned int>(b));
}
static inline VMM_MAP_FLAGS operator|=(VMM_MAP_FLAGS &a, VMM_MAP_FLAGS b) {
    return a = a | b;
}

} // namespace krnl

#endif

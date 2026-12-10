/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef YJKOS_TOOLBOX_ENDIAN_HH__
#define YJKOS_TOOLBOX_ENDIAN_HH__
#include <stdint.h>

namespace tb {

/** Reads a 16-bit little-endian integer from `ptr`. */
static inline uint16_t u16le_at(uint8_t const *ptr) {
    return ((uint32_t)ptr[1] << 8U) | (uint32_t)ptr[0];
}

/** Reads a 32-bit little-endian integer from `ptr`. */
static inline uint32_t u32le_at(uint8_t const *ptr) {
    return ((uint32_t)ptr[3] << 24U) |
           ((uint32_t)ptr[2] << 16U) |
           ((uint32_t)ptr[1] << 8U) |
           (uint32_t)ptr[0];
}

} // namespace tb

#endif

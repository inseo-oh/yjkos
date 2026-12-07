/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef INCLUDE_USER_SYSTEM_HH__
#define INCLUDE_USER_SYSTEM_HH__
#include <stdint.h>

namespace u {

namespace system {

/** @return Userspace page size in bytes. */
uint64_t page_size(void);

} // namespace system

} // namespace u
#endif

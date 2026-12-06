/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

#ifndef USER_YJKOS_PS2_H__
#define USER_YJKOS_PS2_H__
#include <kernel/kernel.hh>
#include <stdint.h>

namespace u {

namespace ps2 {

/** Initializes the PS/2 device support. */
void init(void);

} /* namespace ps2 */

} /* namespace u */

#endif

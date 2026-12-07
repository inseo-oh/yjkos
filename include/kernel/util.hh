/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef INCLUDE_KERNEL_UTIL_HH__
#define INCLUDE_KERNEL_UTIL_HH__

/** Checks whether adding two nonnegative values exceeds a maximum. */
#define krnl_add_will_overflow(_x, _y, _max_value) ((_max_value) - (_y) < (_x))
/** Checks whether multiplying nonnegative values exceeds a maximum. */
#define krnl_mul_will_overflow(_x, _y, _max_value) ((_max_value) / (_y) < (_x))

#endif

/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef YJKOS_TOOLBOX_HUMSIZE_HH__
#define YJKOS_TOOLBOX_HUMSIZE_HH__
#include <toolbox/base.hh>

namespace tb {

namespace humsize {

/**
 * Converts a byte length to a value and unit suitable for display.
 * @param len_out Output parameter that receives the scaled length.
 * @param unit_out Output parameter that receives the unit string.
 * @param in_len Length in bytes to convert.
 *
 * @note Units are B, K, M, and G; values are scaled by powers of 1024.
 */
void to_readable_len(long *len_out, char const **unit_out, long in_len);

} // namespace humsize

} // namespace tb

#endif

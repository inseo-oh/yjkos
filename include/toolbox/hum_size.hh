/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef YJKOS_TOOLBOX_HUM_SIZE_HH__
#define YJKOS_TOOLBOX_HUM_SIZE_HH__
#include <toolbox/base.hh>

namespace tb {

namespace hum_size {

void split_bytes_for_display(long *display_value_out, char const **unit_out, long byte_len);

} // namespace hum_size

} // namespace tb

#endif

// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once
#include <toolbox/base.hh>

namespace tb {

namespace hum_size {

void to_human_readable_size(long *display_value_out, char const **unit_out, long byte_len);

} // namespace hum_size

} // namespace tb

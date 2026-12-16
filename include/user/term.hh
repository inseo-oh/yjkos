/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef INCLUDE_USER_TERM_HH__
#define INCLUDE_USER_TERM_HH__

namespace u {

namespace term {

void init(void);

void write(char const *str);

void flush(void);

} // namespace term

} // namespace u
#endif

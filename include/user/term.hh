/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef INCLUDE_USER_TERM_HH__
#define INCLUDE_USER_TERM_HH__

namespace u {

namespace term {

/** Initializes the userspace text terminal. Repeated calls have no effect. */
void init(void);

/**
 * Writes a null-terminated string to the terminal.
 * @param str String to write.
 */
void write(char const *str);

/** Displays any buffered terminal output. */
void flush(void);

} // namespace term

} // namespace u
#endif

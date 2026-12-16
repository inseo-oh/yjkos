/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

#ifndef COMMANDS_COMMAND_HH__
#define COMMANDS_COMMAND_HH__
#include <kernel/result.hh>
#include <stddef.h>
#include <vector.hh>

namespace u {

namespace command {

extern char *s_cwd; /* TODO: Move this to somewhere better */

void run();

} // namespace command

} // namespace u

#endif

/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

/** @file */
#ifndef COMMANDS_COMMAND_HH__
#define COMMANDS_COMMAND_HH__
#include <kernel/result.hh>
#include <stddef.h>
#include <vector.hh>

namespace u {
namespace command {

/** Current working directory path owned by the command subsystem. */
extern char *s_cwd; /* TODO: Move this to somewhere better */

/** Runs the command prompt until the system is shut down or reset. */
void run();

} // namespace command
} // namespace u

#endif

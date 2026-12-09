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

/** Runs the command prompt until the system is shut down or reset. */
void run();

} // namespace command
} // namespace u

#endif

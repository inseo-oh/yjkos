/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <user/system.hh>

uint64_t u::system::page_size(void) {
    /* TODO: Get this from kernel */
    return 4096;
}

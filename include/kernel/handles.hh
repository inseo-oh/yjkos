/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef INCLUDE_KERNEL_HANDLES_HH__
#define INCLUDE_KERNEL_HANDLES_HH__
#include <kernel/result.hh>
#include <stdint.h>

namespace krnl {

typedef char const *HANDLE_TYPE;
typedef int32_t HANDLE;

#ifdef YJKERNEL_SOURCE

RESULT handle_alloc(HANDLE *handle_out, HANDLE_TYPE handle_type, void *payload);
void handle_free(HANDLE handle);
HANDLE_TYPE handle_type_of(HANDLE handle);
void *handle_get_data(HANDLE handle);
void handles_show(void);

#endif

} // namespace krnl

#endif

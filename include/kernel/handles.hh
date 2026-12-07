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

/** String that identifies a handle's type. */
typedef char const *HANDLE_TYPE;
/** Integer identifier for an allocated handle. */
typedef int32_t HANDLE;

#ifdef YJKERNEL_SOURCE

RESULT handle_alloc(HANDLE *handle_out, HANDLE_TYPE type, void *data);
void handle_free(HANDLE handle);
HANDLE_TYPE handle_type_of(HANDLE handle);
void *handle_get(HANDLE handle);
void handles_show(void);

#endif

} // namespace krnl

#endif

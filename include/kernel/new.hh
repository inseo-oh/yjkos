/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

/** @file */
#ifndef YJKERNEL_KERNEL_NEW_H__
#define YJKERNEL_KERNEL_NEW_H__
#include <stddef.h>

inline void *operator new(size_t, void *storage) throw() {
    return storage;
}

inline void operator delete(void *, void *) throw() {}

#endif

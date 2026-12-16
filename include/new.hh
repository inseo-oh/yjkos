/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

#ifndef YJKERNEL_NEW_H__
#define YJKERNEL_NEW_H__
#include <stddef.h>

struct NOTHROW_T {};
extern NOTHROW_T const NOTHROW;

void *operator new(size_t size, NOTHROW_T const &tag) throw();

void *operator new[](size_t size, NOTHROW_T const &tag) throw();

void operator delete(void *ptr) throw();

void operator delete[](void *ptr) throw();

void operator delete(void *ptr, NOTHROW_T const &tag) throw();

void operator delete[](void *ptr, NOTHROW_T const &tag) throw();

inline void *operator new(size_t size, void *storage) throw() {
    (void)size;
    return storage;
}
inline void operator delete(void *, void *) throw() {}

#endif

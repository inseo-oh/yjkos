/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <kernel/kernel.hh>
#include <kernel/lib/new.hh>
#include <limits.h>
#include <stddef.h>

void *operator new(size_t size) throw() {
    if (size > (size_t)LONG_MAX) {
        return NULL;
    }
    return kmalloc((long)size);
}

void operator delete(void *ptr) throw() {
    kfree(ptr);
}

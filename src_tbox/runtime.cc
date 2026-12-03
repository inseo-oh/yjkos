/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

extern "C" {

void *__dso_handle __attribute__((visibility("hidden"))) = &__dso_handle;

typedef void (*ATEXIT_FUNCTION)(void *);

int __cxa_atexit(ATEXIT_FUNCTION, void *, void *) {
    return 0;
}
}

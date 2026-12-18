// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include <toolbox/heap.h>
#include <stddef.h>
#include <toolbox/assert.h>
#include <toolbox/base.h>
#include <string.h>

// https://pubs.opengroup.org/onlinepubs/9799919799/functions/strdup.html
char *strdup(char const *s) {
    char *mem;
    size_t size = strlen(s) + 1;
    if (size == 0) {
        goto oom;
    }
    mem = heap_malloc(size);
    if (mem == NULL) {
        goto oom;
    }
    memcpy(mem, s, size - 1);
    mem[size - 1] = '\0';
    return mem;
oom:
#ifndef YJKERNEL_SOURCE
    // We don't have global errno in kernel, so errno setup can only be done in userspace libc.
    assert(!"TODO: Set errno value");
#endif
    return NULL;
}

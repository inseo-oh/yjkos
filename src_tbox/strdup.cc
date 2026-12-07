/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <new.hh>
#include <stddef.h>
#include <toolbox/assert.hh>
#include <toolbox/base.hh>
#include <toolbox/memory.hh>
#include <toolbox/string.hh>

/* https://pubs.opengroup.org/onlinepubs/9799919799/functions/strdup.html */
char *tb::string::strdup(char const *s) {
    char *mem;
    size_t size = tb::string::strlen(s) + 1;
    if (size == 0) {
        goto oom;
    }
    mem = new (NOTHROW) char[size];
    if (mem == NULL) {
        goto oom;
    }
    tb::memory::copy(mem, s, size - 1);
    mem[size - 1] = '\0';
    return mem;
oom:
#ifndef YJKERNEL_SOURCE
    /*
     * We don't have global errno in kernel, so errno setup can only be done in userspace libc.
     */
    tb_assert(!"TODO: Set errno value");
#endif
    return NULL;
}

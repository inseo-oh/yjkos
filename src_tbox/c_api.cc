/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <stddef.h>
#include <toolbox/c_api.h>
#include <toolbox/memory.hh>
#include <toolbox/string.hh>

/* C compatibility for the vendored libelf implementation. */
extern "C" void tb_memcpy(void *dest, const void *src, size_t n) {
    tb::memory::copy(dest, src, n);
}
extern "C" void tb_memset(void *s, int c, size_t n) {
    tb::memory::set(s, c, n);
}
extern "C" int tb_memcmp(char const *s1, char const *s2, size_t n) {
    return tb::memory::compare(s1, s2, n);
}
extern "C" size_t tb_strlen(char const *s) {
    return tb::string::strlen(s);
}
extern "C" int tb_strcmp(char const *s1, char const *s2) {
    return tb::string::strcmp(s1, s2);
}
extern "C" int tb_strncmp(char const *s1, char const *s2, size_t n) {
    return tb::string::strncmp(s1, s2, n);
}

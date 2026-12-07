/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

/**
 * @file
 * Kernel aliases for selected toolbox string and memory functions.
 * These aliases retain the toolbox function signatures and may not match the
 * standard C function signatures.
 */
#ifndef YJKERNEL_STRING_H__
#define YJKERNEL_STRING_H__

#ifdef __cplusplus
#include <toolbox/memory.hh>
#include <toolbox/string.hh>
#else
#include <toolbox/c_api.h>
#endif

/** Copies `n` bytes from `src` to `dest`. The memory ranges must not overlap. */
#ifdef __cplusplus
#define memcpy tb::memory::copy
/** Sets each of the `n` bytes at `s` to the value of `c` converted to `char`. */
#define memset tb::memory::set
/** Compares the first `n` bytes of `s1` and `s2`. */
#define memcmp tb::memory::compare
/** Returns the length of `s`, excluding its terminating null byte. */
#define strlen tb::string::strlen
/** Compares the null-terminated strings `s1` and `s2`. */
#define strcmp tb::string::strcmp
/** Compares up to `n` characters of the null-terminated strings `s1` and `s2`. */
#define strncmp tb::string::strncmp
#else
#define memcpy tb_memcpy
/** Sets each of the `n` bytes at `s` to the value of `c` converted to `char`. */
#define memset tb_memset
/** Compares the first `n` bytes of `s1` and `s2`. */
#define memcmp tb_memcmp
/** Returns the length of `s`, excluding its terminating null byte. */
#define strlen tb_strlen
/** Compares the null-terminated strings `s1` and `s2`. */
#define strcmp tb_strcmp
/** Compares up to `n` characters of the null-terminated strings `s1` and `s2`. */
#define strncmp tb_strncmp
#endif

#endif

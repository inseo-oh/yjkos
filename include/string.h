/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

#ifndef YJKERNEL_STRING_H__
#define YJKERNEL_STRING_H__

#ifdef __cplusplus
#include <toolbox/memory.hh>
#include <toolbox/string.hh>
#else
#include <toolbox/c_api.h>
#endif

#ifdef __cplusplus
#define memcpy tb::memory::copy
#define memset tb::memory::set
#define memcmp tb::memory::compare
#define strlen tb::string::strlen
#define strcmp tb::string::strcmp
#define strncmp tb::string::strncmp
#else
#define memcpy tb_memcpy
#define memset tb_memset
#define memcmp tb_memcmp
#define strlen tb_strlen
#define strcmp tb_strcmp
#define strncmp tb_strncmp
#endif

#endif

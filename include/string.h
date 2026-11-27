/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef YJKERNEL_STRING_H__
#define YJKERNEL_STRING_H__

#include <kernel/lib.h>

#define memcpy kmemcpy
#define memset kmemset
#define memcmp kmemcmp
#define memmove kmemmove
#define strlen kstrlen
#define strcmp kstrcmp
#define strncmp kstrncmp

#endif
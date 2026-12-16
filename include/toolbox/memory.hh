/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef YJKOS_TOOLBOX_MEMORY_HH__
#define YJKOS_TOOLBOX_MEMORY_HH__
#include <toolbox/base.hh>

namespace tb {

namespace memory {

void set(void *dest, int byte_value, size_t n);

void copy(void *TB_RESTRICT dest, const void *TB_RESTRICT src, size_t n);

void copy_u32_words(void *TB_RESTRICT dest, const void *TB_RESTRICT src, size_t word_count);

int compare(char const *first, char const *second, size_t byte_count);

} // namespace memory

} // namespace tb

#endif

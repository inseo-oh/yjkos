// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once
#include <toolbox/base.h>
#include <toolbox/util.h>

typedef size_t BITMAP_WORD;
static const size_t bits_per_word = sizeof(BITMAP_WORD) * 8;
typedef struct BITMAP {
    BITMAP_WORD *words;
    long words_len;
} BITMAP;

static const long bitmap_not_found = -1;
static inline long bitmap_needed_word_count(long bits) {
    return size_to_blocks(bits, bits_per_word);
}
long bitmap_find_first_set_bit(BITMAP const *self, long start_pos);
long bitmap_find_last_contig_bit(BITMAP const *self, long start_pos);
long bitmap_find_first_contig_set_bits(BITMAP const *self, long start_pos, long min_len);
bool bitmap_are_bits_set(BITMAP const *self, long offset, long len);
void bitmap_set_bits(BITMAP *self, long offset, long len);
void bitmap_clear_bits(BITMAP *self, long offset, long len);
void bitmap_set_bit(BITMAP *self, long offset);
void bitmap_clear_bit(BITMAP *self, long offset);
bool bitmap_is_bit_set(BITMAP const *self, long offset);

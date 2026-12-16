/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef YJKOS_TOOLBOX_BITMAP_HH__
#define YJKOS_TOOLBOX_BITMAP_HH__
#include <toolbox/base.hh>
#include <toolbox/util.hh>

namespace tb {

typedef size_t BITMAP_WORD;
static const size_t bits_per_word = sizeof(BITMAP_WORD) * 8;

struct BITMAP {
    BITMAP_WORD *words;
    long words_len;

    static inline long needed_word_count(long bits) {
        return tb::size_to_blocks(bits, tb::bits_per_word);
    }

    long find_first_set_bit(long start_pos) const;

    long find_last_contig_bit(long start_pos) const;

    long find_first_contig_set_bits(long start_pos, long min_len) const;

    bool are_bits_set(long offset, long len) const;

    void set_bits(long offset, long len);

    void clear_bits(long offset, long len);

    void set_bit(long offset);

    void clear_bit(long offset);

    bool is_bit_set(long offset) const;
};

static const long bitmap_not_found = -1;

} // namespace tb

#endif

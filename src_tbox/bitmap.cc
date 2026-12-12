/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <stddef.h>
#include <stdint.h>
#include <toolbox/base.hh>
#include <toolbox/bitmap.hh>

static const tb::BITMAP_WORD WORD_ALL_ONES = ~0;

static long find_first_set_bit_in_word(tb::BITMAP_WORD word, size_t start_pos) {
    if (tb::bits_per_word <= start_pos) {
        return tb::bitmap_not_found;
    }
    tb::BITMAP_WORD shifted = (word >> start_pos);
    if (shifted == 0) {
        return tb::bitmap_not_found;
    }
    long index = start_pos;
    while (!(shifted & 1)) {
        if (index == (tb::bits_per_word - 1)) {
            return tb::bitmap_not_found;
        }
        shifted >>= 1;
        index += 1;
    }
    return index;
}
static long find_last_contiguous_bit_in_word(tb::BITMAP_WORD word, size_t start_pos) {
    if (tb::bits_per_word <= start_pos) {
        return tb::bitmap_not_found;
    }
    if (word == WORD_ALL_ONES) {
        return tb::bits_per_word - 1;
    }
    tb::BITMAP_WORD shifted = word >> start_pos;
    if (!(shifted & 0x1)) {
        return tb::bitmap_not_found;
    }
    long index = start_pos;
    while (shifted & 1) {
        shifted >>= 1;
        index += 1;
    }
    return index - 1;
}
static tb::BITMAP_WORD make_bitmask(size_t offset, size_t len) {
    if (len == 0) {
        return 0;
    }
    return (WORD_ALL_ONES >> (tb::bits_per_word - len)) << offset;
}

long tb::bitmap::find_first_set_bit(tb::BITMAP const *self, long start_pos) {
    long start_word_idx = start_pos / tb::bits_per_word;
    long bit_offset = start_pos % tb::bits_per_word;
    for (long word_idx = start_word_idx; word_idx < self->words_len; word_idx++) {
        long idx = find_first_set_bit_in_word(self->words[word_idx], bit_offset);
        if (idx != tb::bitmap_not_found) {
            return (word_idx * tb::bits_per_word) + idx;
        }
        bit_offset = 0;
    }
    return tb::bitmap_not_found;
}
long tb::bitmap::find_last_contiguous_bit(tb::BITMAP const *self, long start_pos) {
    long start_word_idx = start_pos / tb::bits_per_word;
    long bit_offset = start_pos % tb::bits_per_word;
    if (self->words_len <= start_word_idx) {
        return tb::bitmap_not_found;
    }
    for (long word_idx = start_word_idx; word_idx < self->words_len; word_idx++) {
        long idx = find_last_contiguous_bit_in_word(self->words[word_idx], bit_offset);
        if ((idx != (tb::bits_per_word - 1)) ||
            /*  We found 1 at MSB, and it doesn't continue on the next word */
            ((idx == (tb::bits_per_word - 1)) && ((word_idx + 1) < self->words_len) && ((self->words[word_idx + 1] & 0x1) == 0))) {
            return (word_idx * tb::bits_per_word) + idx;
        }
        bit_offset = 0;
    }
    return (self->words_len * tb::bits_per_word) - 1;
}
long tb::bitmap::find_set_bits(tb::BITMAP const *self, long start_pos, long min_len) {
    long first_bit_idx = start_pos;
    long last_bit_idx;
    while (1) {
        long found = tb::bitmap::find_first_set_bit(self, first_bit_idx);
        if (found == tb::bitmap_not_found) {
            return tb::bitmap_not_found;
        }
        first_bit_idx = found;
        last_bit_idx = tb::bitmap::find_last_contiguous_bit(self, first_bit_idx);
        long found_len = last_bit_idx - first_bit_idx + 1;
        if (min_len <= found_len) {
            return first_bit_idx;
        }
        first_bit_idx = last_bit_idx + 1;
    }
}
bool tb::bitmap::are_bits_set(tb::BITMAP const *self, long offset, long len) {
    if (len == 0) {
        return false;
    }
    long word_idx = offset / tb::bits_per_word;
    long bit_offset = offset % tb::bits_per_word;
    long remaining_len = len;
    long current_len;
    while (remaining_len != 0) {
        if (self->words_len <= word_idx) {
            return false;
        }
        tb::BITMAP_WORD word = self->words[word_idx];
        if (word == 0) {
            return false;
        }
        current_len = remaining_len;
        if ((long)tb::bits_per_word < (bit_offset + current_len)) {
            current_len = tb::bits_per_word - bit_offset;
        }
        tb::BITMAP_WORD mask = make_bitmask(bit_offset, current_len);
        if ((word & mask) != mask) {
            return false;
        }
        remaining_len -= current_len;
        word_idx += 1;
        bit_offset = 0;
    }
    return true;
}
void tb::bitmap::set_bits(tb::BITMAP *self, long offset, long len) {
    if (len == 0) {
        return;
    }
    long word_idx = offset / tb::bits_per_word;
    long bit_offset = offset % tb::bits_per_word;
    long remaining_len = len;
    long current_len;
    while (remaining_len != 0) {
        if (self->words_len <= word_idx) {
            break;
        }
        current_len = remaining_len;
        if ((long)tb::bits_per_word < (bit_offset + current_len)) {
            current_len = tb::bits_per_word - bit_offset;
        }
        tb::BITMAP_WORD mask = make_bitmask(bit_offset, current_len);
        self->words[word_idx] |= mask;
        remaining_len -= current_len;
        word_idx += 1;
        bit_offset = 0;
    }
}
void tb::bitmap::clear_bits(tb::BITMAP *self, long offset, long len) {
    if (len == 0) {
        return;
    }
    long word_idx = offset / tb::bits_per_word;
    long bit_offset = offset % tb::bits_per_word;
    long remaining_len = len;
    long current_len;
    while (remaining_len != 0) {
        if (self->words_len <= word_idx) {
            break;
        }
        current_len = remaining_len;
        if ((long)tb::bits_per_word < (bit_offset + current_len)) {
            current_len = tb::bits_per_word - bit_offset;
        }
        tb::BITMAP_WORD mask = make_bitmask(bit_offset, current_len);
        self->words[word_idx] &= ~mask;
        remaining_len -= current_len;
        word_idx += 1;
        bit_offset = 0;
    }
}
void tb::bitmap::set_bit(tb::BITMAP *self, long offset) {
    if (offset < 0 || self->words_len <= (long)(offset / tb::bits_per_word)) {
        return;
    }
    tb::BITMAP_WORD mask = (tb::BITMAP_WORD)1 << (offset % tb::bits_per_word);
    self->words[offset / tb::bits_per_word] |= mask;
}
void tb::bitmap::clear_bit(tb::BITMAP *self, long offset) {
    if (offset < 0 || self->words_len <= (long)(offset / tb::bits_per_word)) {
        return;
    }
    tb::BITMAP_WORD mask = (tb::BITMAP_WORD)1 << (offset % tb::bits_per_word);
    self->words[offset / tb::bits_per_word] &= ~mask;
}
bool tb::bitmap::is_bit_set(tb::BITMAP const *self, long offset) {
    if (offset < 0 || self->words_len <= (long)(offset / tb::bits_per_word)) {
        return false;
    }
    tb::BITMAP_WORD mask = (tb::BITMAP_WORD)1 << (offset % tb::bits_per_word);
    return (self->words[offset / tb::bits_per_word] & mask) != 0;
}

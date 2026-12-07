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
    if (BITS_PER_WORD <= start_pos) {
        return BITMAP_NOT_FOUND;
    }
    tb::BITMAP_WORD shifted = (word >> start_pos);
    if (shifted == 0) {
        return BITMAP_NOT_FOUND;
    }
    long index = start_pos;
    while (!(shifted & 1)) {
        if (index == (BITS_PER_WORD - 1)) {
            return BITMAP_NOT_FOUND;
        }
        shifted >>= 1;
        index += 1;
    }
    return index;
}
static long find_last_contiguous_bit_in_word(tb::BITMAP_WORD word, size_t start_pos) {
    if (BITS_PER_WORD <= start_pos) {
        return BITMAP_NOT_FOUND;
    }
    if (word == WORD_ALL_ONES) {
        return BITS_PER_WORD - 1;
    }
    tb::BITMAP_WORD shifted = word >> start_pos;
    if (!(shifted & 0x1)) {
        return BITMAP_NOT_FOUND;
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
    return (WORD_ALL_ONES >> (BITS_PER_WORD - len)) << offset;
}

long tb::bitmap::find_first_set_bit(tb::BITMAP const *self, long start_pos) {
    long start_word_idx = start_pos / BITS_PER_WORD;
    long bit_offset = start_pos % BITS_PER_WORD;
    for (long word_idx = start_word_idx; word_idx < self->words_len; word_idx++) {
        long idx = find_first_set_bit_in_word(self->words[word_idx], bit_offset);
        if (idx != BITMAP_NOT_FOUND) {
            return (word_idx * BITS_PER_WORD) + idx;
        }
        bit_offset = 0;
    }
    return BITMAP_NOT_FOUND;
}
long tb::bitmap::find_last_contiguous_bit(tb::BITMAP const *self, long start_pos) {
    long start_word_idx = start_pos / BITS_PER_WORD;
    long bit_offset = start_pos % BITS_PER_WORD;
    if (self->words_len <= start_word_idx) {
        return BITMAP_NOT_FOUND;
    }
    for (long word_idx = start_word_idx; word_idx < self->words_len; word_idx++) {
        long idx = find_last_contiguous_bit_in_word(self->words[word_idx], bit_offset);
        if ((idx != (BITS_PER_WORD - 1)) ||
            /*  We found 1 at MSB, and it doesn't continue on the next word */
            ((idx == (BITS_PER_WORD - 1)) && ((word_idx + 1) < self->words_len) && ((self->words[word_idx + 1] & 0x1) == 0))) {
            return (word_idx * BITS_PER_WORD) + idx;
        }
        bit_offset = 0;
    }
    return (self->words_len * BITS_PER_WORD) - 1;
}
long tb::bitmap::find_set_bits(tb::BITMAP const *self, long start_pos, long min_len) {
    long first_bit_idx = start_pos;
    long last_bit_idx;
    while (1) {
        long found = tb::bitmap::find_first_set_bit(self, first_bit_idx);
        if (found == BITMAP_NOT_FOUND) {
            return BITMAP_NOT_FOUND;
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
    long word_idx = offset / BITS_PER_WORD;
    long bit_offset = offset % BITS_PER_WORD;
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
        if ((long)BITS_PER_WORD < (bit_offset + current_len)) {
            current_len = BITS_PER_WORD - bit_offset;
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
    long word_idx = offset / BITS_PER_WORD;
    long bit_offset = offset % BITS_PER_WORD;
    long remaining_len = len;
    long current_len;
    while (remaining_len != 0) {
        if (self->words_len <= word_idx) {
            break;
        }
        current_len = remaining_len;
        if ((long)BITS_PER_WORD < (bit_offset + current_len)) {
            current_len = BITS_PER_WORD - bit_offset;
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
    long word_idx = offset / BITS_PER_WORD;
    long bit_offset = offset % BITS_PER_WORD;
    long remaining_len = len;
    long current_len;
    while (remaining_len != 0) {
        if (self->words_len <= word_idx) {
            break;
        }
        current_len = remaining_len;
        if ((long)BITS_PER_WORD < (bit_offset + current_len)) {
            current_len = BITS_PER_WORD - bit_offset;
        }
        tb::BITMAP_WORD mask = make_bitmask(bit_offset, current_len);
        self->words[word_idx] &= ~mask;
        remaining_len -= current_len;
        word_idx += 1;
        bit_offset = 0;
    }
}
void tb::bitmap::set_bit(tb::BITMAP *self, long offset) {
    if (self->words_len <= (long)(offset / BITS_PER_WORD)) {
        return;
    }
    self->words[offset / BITS_PER_WORD] |= 1 << (offset % BITS_PER_WORD);
}
void tb::bitmap::clear_bit(tb::BITMAP *self, long offset) {
    if (self->words_len <= (long)(offset / BITS_PER_WORD)) {
        return;
    }
    self->words[offset / BITS_PER_WORD] &= ~(1 << (offset % BITS_PER_WORD));
}
bool tb::bitmap::is_bit_set(tb::BITMAP const *self, long offset) {
    if (self->words_len <= (long)(offset / BITS_PER_WORD)) {
        return false;
    }
    return (self->words[offset / BITS_PER_WORD] & (1 << (offset % BITS_PER_WORD)));
}

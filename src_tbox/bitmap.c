// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include <stddef.h>
#include <stdint.h>
#include <toolbox/base.h>
#include <toolbox/bitmap.h>

static const BITMAP_WORD WORD_ALL_ONES = ~0;

static long find_first_set_bit_in_word(BITMAP_WORD word, size_t start_pos) {
    if (bits_per_word <= start_pos) {
        return bitmap_not_found;
    }
    BITMAP_WORD shifted = (word >> start_pos);
    if (shifted == 0) {
        return bitmap_not_found;
    }
    long idx = start_pos;
    while (!(shifted & 1)) {
        if (idx == (bits_per_word - 1)) {
            return bitmap_not_found;
        }
        shifted >>= 1;
        idx += 1;
    }
    return idx;
}
static long find_last_contig_bit_in_word(BITMAP_WORD word, size_t start_pos) {
    if (bits_per_word <= start_pos) {
        return bitmap_not_found;
    }
    if (word == WORD_ALL_ONES) {
        return bits_per_word - 1;
    }
    BITMAP_WORD shifted = word >> start_pos;
    if (!(shifted & 0x1)) {
        return bitmap_not_found;
    }
    long idx = start_pos;
    while (shifted & 1) {
        shifted >>= 1;
        idx += 1;
    }
    return idx - 1;
}
static BITMAP_WORD make_bitmask(size_t offset, size_t len) {
    if (len == 0) {
        return 0;
    }
    return (WORD_ALL_ONES >> (bits_per_word - len)) << offset;
}

long bitmap_find_first_set_bit(BITMAP const *self, long start_pos) {
    long start_word_idx = start_pos / bits_per_word;
    long bit_offset = start_pos % bits_per_word;
    for (long word_idx = start_word_idx; word_idx < self->words_len; word_idx++) {
        long idx = find_first_set_bit_in_word(self->words[word_idx], bit_offset);
        if (idx != bitmap_not_found) {
            return (word_idx * bits_per_word) + idx;
        }
        bit_offset = 0;
    }
    return bitmap_not_found;
}
long bitmap_find_last_contig_bit(BITMAP const *self, long start_pos) {
    long start_word_idx = start_pos / bits_per_word;
    long bit_offset = start_pos % bits_per_word;
    if (self->words_len <= start_word_idx) {
        return bitmap_not_found;
    }
    for (long word_idx = start_word_idx; word_idx < self->words_len; word_idx++) {
        long idx = find_last_contig_bit_in_word(self->words[word_idx], bit_offset);
        if ((idx != (bits_per_word - 1)) ||
            //  We found 1 at MSB, and it doesn't continue on the next word
            ((idx == (bits_per_word - 1)) && ((word_idx + 1) < self->words_len) && ((self->words[word_idx + 1] & 0x1) == 0))) {
            return (word_idx * bits_per_word) + idx;
        }
        bit_offset = 0;
    }
    return (self->words_len * bits_per_word) - 1;
}
long bitmap_find_first_contig_set_bits(BITMAP const *self, long start_pos, long min_len) {
    long first_bit_idx = start_pos;
    long last_bit_idx;
    while (1) {
        long found = bitmap_find_first_set_bit(self, first_bit_idx);
        if (found == bitmap_not_found) {
            return bitmap_not_found;
        }
        first_bit_idx = found;
        last_bit_idx = bitmap_find_last_contig_bit(self, first_bit_idx);
        long found_len = last_bit_idx - first_bit_idx + 1;
        if (min_len <= found_len) {
            return first_bit_idx;
        }
        first_bit_idx = last_bit_idx + 1;
    }
}
bool bitmap_are_bits_set(BITMAP const *self, long offset, long len) {
    if (len == 0) {
        return false;
    }
    long word_idx = offset / bits_per_word;
    long bit_offset = offset % bits_per_word;
    long remaining_len = len;
    long current_len;
    while (remaining_len != 0) {
        if (self->words_len <= word_idx) {
            return false;
        }
        BITMAP_WORD word = self->words[word_idx];
        if (word == 0) {
            return false;
        }
        current_len = remaining_len;
        if ((long)bits_per_word < (bit_offset + current_len)) {
            current_len = bits_per_word - bit_offset;
        }
        BITMAP_WORD mask = make_bitmask(bit_offset, current_len);
        if ((word & mask) != mask) {
            return false;
        }
        remaining_len -= current_len;
        word_idx += 1;
        bit_offset = 0;
    }
    return true;
}
void bitmap_set_bits(BITMAP *self, long offset, long len) {
    if (len == 0) {
        return;
    }
    long word_idx = offset / bits_per_word;
    long bit_offset = offset % bits_per_word;
    long remaining_len = len;
    long current_len;
    while (remaining_len != 0) {
        if (self->words_len <= word_idx) {
            break;
        }
        current_len = remaining_len;
        if ((long)bits_per_word < (bit_offset + current_len)) {
            current_len = bits_per_word - bit_offset;
        }
        BITMAP_WORD mask = make_bitmask(bit_offset, current_len);
        self->words[word_idx] |= mask;
        remaining_len -= current_len;
        word_idx += 1;
        bit_offset = 0;
    }
}
void bitmap_clear_bits(BITMAP *self, long offset, long len) {
    if (len == 0) {
        return;
    }
    long word_idx = offset / bits_per_word;
    long bit_offset = offset % bits_per_word;
    long remaining_len = len;
    long current_len;
    while (remaining_len != 0) {
        if (self->words_len <= word_idx) {
            break;
        }
        current_len = remaining_len;
        if ((long)bits_per_word < (bit_offset + current_len)) {
            current_len = bits_per_word - bit_offset;
        }
        BITMAP_WORD mask = make_bitmask(bit_offset, current_len);
        self->words[word_idx] &= ~mask;
        remaining_len -= current_len;
        word_idx += 1;
        bit_offset = 0;
    }
}
void bitmap_set_bit(BITMAP *self, long offset) {
    if (offset < 0 || self->words_len <= (long)(offset / bits_per_word)) {
        return;
    }
    BITMAP_WORD mask = (BITMAP_WORD)1 << (offset % bits_per_word);
    self->words[offset / bits_per_word] |= mask;
}
void bitmap_clear_bit(BITMAP *self, long offset) {
    if (offset < 0 || self->words_len <= (long)(offset / bits_per_word)) {
        return;
    }
    BITMAP_WORD mask = (BITMAP_WORD)1 << (offset % bits_per_word);
    self->words[offset / bits_per_word] &= ~mask;
}
bool bitmap_is_bit_set(BITMAP const *self, long offset) {
    if (offset < 0 || self->words_len <= (long)(offset / bits_per_word)) {
        return false;
    }
    BITMAP_WORD mask = (BITMAP_WORD)1 << (offset % bits_per_word);
    return (self->words[offset / bits_per_word] & mask) != 0;
}

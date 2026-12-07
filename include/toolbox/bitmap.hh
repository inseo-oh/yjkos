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

namespace bitmap {

/**
 * Returns the number of words needed to store `bits` bitmap bits.
 * @param bits Number of bits to store.
 * @return Number of words required.
 */
static inline long needed_word_count(long bits) {
    return tb::util::size_to_blocks(bits, tb::bits_per_word);
}

/**
 * Finds the first set bit at or after `start_pos`.
 * @param self Bitmap to search.
 * @param start_pos First bit position to examine.
 * @return Index of the first set bit, or tb::bitmap_not_found if none is found.
 */
long find_first_set_bit(BITMAP const *self, long start_pos);

/**
 * Finds the last bit in the contiguous set-bit range beginning at `start_pos`.
 * @param self Bitmap to search.
 * @param start_pos First bit in the range.
 * @return Index of the last contiguous set bit, or tb::bitmap_not_found if `start_pos` is not set.
 */
long find_last_contiguous_bit(BITMAP const *self, long start_pos);

/**
 * Finds the first contiguous set-bit range of at least `min_len` bits.
 * @param self Bitmap to search.
 * @param start_pos First bit position to examine.
 * @param min_len Minimum number of contiguous set bits.
 * @return Starting index of the range, or tb::bitmap_not_found if no range is found.
 */
long find_set_bits(BITMAP const *self, long start_pos, long min_len);

/**
 * Returns whether all `len` bits starting at `offset` are set.
 * @param self Bitmap to examine.
 * @param offset Starting bit position.
 * @param len Number of bits to examine.
 * @return true if all bits are set; otherwise, false. A zero-length range returns false.
 */
bool are_bits_set(BITMAP const *self, long offset, long len);

/**
 * Sets `len` bits starting at `offset`. Bits beyond the bitmap are ignored.
 * @param self Bitmap to update.
 * @param offset Starting bit position.
 * @param len Number of bits to set.
 */
void set_bits(BITMAP *self, long offset, long len);

/**
 * Clears `len` bits starting at `offset`. Bits beyond the bitmap are ignored.
 * @param self Bitmap to update.
 * @param offset Starting bit position.
 * @param len Number of bits to clear.
 */
void clear_bits(BITMAP *self, long offset, long len);

/**
 * Sets the bit at `offset`. Out-of-range offsets are ignored.
 * @param self Bitmap to update.
 * @param offset Bit position to set.
 */
void set_bit(BITMAP *self, long offset);

/**
 * Clears the bit at `offset`. Out-of-range offsets are ignored.
 * @param self Bitmap to update.
 * @param offset Bit position to clear.
 */
void clear_bit(BITMAP *self, long offset);

/**
 * Returns whether the bit at `offset` is set. Returns false if `offset` is out of range.
 * @param self Bitmap to examine.
 * @param offset Bit position to examine.
 * @return true if the bit is set; otherwise, false.
 */
bool is_bit_set(BITMAP const *self, long offset);

} // namespace bitmap

} // namespace tb

#endif

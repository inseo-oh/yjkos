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

/** Integer type used to store bitmap bits. */
typedef size_t BITMAP_WORD;
/** Number of bits in a BITMAP_WORD. */
static const size_t bits_per_word = sizeof(BITMAP_WORD) * 8;

/** Bitmap backed by a caller-provided, fixed-capacity word array. */
struct BITMAP {
    BITMAP_WORD *words; /**< Word array that stores the bits. */
    long words_len;     /**< Number of words in `words`. */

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
     * @param start_pos First bit position to examine.
     * @return Index of the first set bit, or tb::bitmap_not_found if none is found.
     */
    long find_first_set_bit(long start_pos) const;

    /**
     * Finds the last bit in the contiguous set-bit range beginning at `start_pos`.
     * @param start_pos First bit in the range.
     * @return Index of the last contiguous set bit, or tb::bitmap_not_found if `start_pos` is not set.
     */
    long find_last_contiguous_bit(long start_pos) const;

    /**
     * Finds the first contiguous set-bit range of at least `min_len` bits.
     * @param start_pos First bit position to examine.
     * @param min_len Minimum number of contiguous set bits.
     * @return Starting index of the range, or tb::bitmap_not_found if no range is found.
     */
    long find_set_bits(long start_pos, long min_len) const;

    /**
     * Returns whether all `len` bits starting at `offset` are set.
     * @param offset Starting bit position.
     * @param len Number of bits to examine.
     * @return true if all bits are set; otherwise, false. A zero-length range returns false.
     */
    bool are_bits_set(long offset, long len) const;

    /**
     * Sets `len` bits starting at `offset`. Bits beyond the bitmap are ignored.
     * @param offset Starting bit position.
     * @param len Number of bits to set.
     */
    void set_bits(long offset, long len);

    /**
     * Clears `len` bits starting at `offset`. Bits beyond the bitmap are ignored.
     * @param offset Starting bit position.
     * @param len Number of bits to clear.
     */
    void clear_bits(long offset, long len);

    /**
     * Sets the bit at `offset`. Out-of-range offsets are ignored.
     * @param offset Bit position to set.
     */
    void set_bit(long offset);

    /**
     * Clears the bit at `offset`. Out-of-range offsets are ignored.
     * @param offset Bit position to clear.
     */
    void clear_bit(long offset);

    /**
     * Returns whether the bit at `offset` is set. Returns false if `offset` is out of range.
     * @param offset Bit position to examine.
     * @return true if the bit is set; otherwise, false.
     */
    bool is_bit_set(long offset) const;
};

/** Returned by bitmap search functions when no matching bit is found. */
static const long bitmap_not_found = -1;

} // namespace tb

#endif

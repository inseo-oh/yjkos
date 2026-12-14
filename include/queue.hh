/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

/** @file */
#ifndef QUEUE_H__
#define QUEUE_H__
#include <kernel/result.hh>
#include <stddef.h>
#include <vector.hh>

namespace tb {

/** Queue backed by a vector. */
template <typename T>
struct QUEUE {
    VECTOR<T> inner; /**< Queue elements, with the front at index zero. */

    QUEUE() {}

    /** @return true if the queue has no elements. */
    bool is_empty() const { return inner.len() == 0; }

    /**
     * Adds an element to the queue.
     * @param item Element to enqueue.
     * @return `krnl::RESULT_OK` on success; otherwise, an error code.
     */
    krnl::RESULT enqueue(T const &item) { return this->inner.insert(&item, 0); }

    /**
     * Removes and returns the oldest element.
     * @param out Receives the removed element.
     * @return true if an element was removed; false if the queue was empty.
     */
    bool dequeue(T *out) {
        if (this->is_empty()) {
            return false;
        }
        *out = this->inner[0];
        this->inner.pop();
        return true;
    }

    /**
     * Copies the oldest element without removing it.
     * @param out Receives the first element.
     * @return true if an element was copied; false if the queue was empty.
     */
    bool peek(T *out) const {
        if (this->is_empty()) {
            return false;
        }
        *out = this->inner[0];
        return true;
    }

private:
    QUEUE(QUEUE const &);
    QUEUE &operator=(QUEUE const &);
};

} /* namespace tb */

#endif

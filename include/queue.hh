/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

/** @file */
#ifndef QUEUE_H__
#define QUEUE_H__
#include <kernel/kernel.hh>
#include <stddef.h>
#include <vector.hh>

namespace tb {

template <typename T>
struct QUEUE {
    VECTOR<T> inner;

    bool is_empty() const { return inner.len() == 0; }
    krnl::RESULT enqueue(T *ptr) { return this->inner.insert(ptr, 0); }
    bool dequeue(T *out) {
        if (this->is_empty()) {
            return false;
        }
        *out = this->inner[0];
        this->inner.pop();
        return true;
    }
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

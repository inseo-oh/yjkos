/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

#ifndef QUEUE_H__
#define QUEUE_H__
#include <kernel/result.hh>
#include <stddef.h>
#include <vector.hh>

namespace tb {

template <typename T>
struct QUEUE {
    VECTOR<T> elements;

    QUEUE() {}

    bool is_empty() const { return elements.len() == 0; }

    krnl::RESULT enqueue(T const &item) { return this->elements.insert(&item, 0); }

    bool dequeue(T *item_out) {
        if (this->is_empty()) {
            return false;
        }
        *item_out = this->elements[0];
        this->elements.pop();
        return true;
    }

    bool peek(T *item_out) const {
        if (this->is_empty()) {
            return false;
        }
        *item_out = this->elements[0];
        return true;
    }

private:
    QUEUE(QUEUE const &);
    QUEUE &operator=(QUEUE const &);
};

} /* namespace tb */

#endif

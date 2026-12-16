/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

#ifndef VECTOR_H__
#define VECTOR_H__
#include <kernel/result.hh>
#include <new.hh>
#include <stddef.h>

namespace tb {


namespace detail {

struct VECTOR {
    void *data;
    long len;
    long capacity;

    VECTOR();
    VECTOR(void *data, long len);
    ~VECTOR();
    krnl::RESULT insert(void const *ptr, long insert_idx, long item_size);
    void remove_by_idx(long idx, long item_size);
    void remove_by_item(void const *ptr, long item_size);
    krnl::RESULT push(void const *ptr, long item_size);
    void pop(long item_size);

private:
    VECTOR(VECTOR const &);
    VECTOR &operator=(VECTOR const &);
};

} /* namespace detail */

template <typename T>
struct VECTOR {
    detail::VECTOR storage;

    VECTOR() {}

    VECTOR(T *data, long len) : storage(data, len) {}

    void move_to(VECTOR<T> *dest) {
        if (dest == this) {
            return;
        }
        ::operator delete[](dest->storage.data);
        dest->storage.data = this->storage.data;
        dest->storage.len = this->storage.len;
        dest->storage.capacity = this->storage.capacity;
        this->storage.data = NULL;
        this->storage.len = 0;
        this->storage.capacity = 0;
    }

    void clear() {
        ::operator delete[](this->storage.data);
        this->storage.data = NULL;
        this->storage.len = 0;
        this->storage.capacity = 0;
    }

    krnl::RESULT insert(T const *ptr, long insert_idx) {
        return this->storage.insert(ptr, insert_idx, sizeof(T));
    }

    void remove_by_idx(long idx) {
        return this->storage.remove_by_idx(idx, sizeof(T));
    }

    void remove_by_item(T const *ptr) {
        return this->storage.remove_by_item(ptr, sizeof(T));
    }

    krnl::RESULT push(T const *ptr) {
        return this->storage.push(ptr, sizeof(T));
    }

    void pop() {
        return this->storage.pop(sizeof(T));
    }

    T &operator[](long idx) {
        return ((T *)this->storage.data)[idx];
    }

    T const &operator[](long idx) const {
        return ((T *)this->storage.data)[idx];
    }

    long len() const {
        return this->storage.len;
    }

    long capacity() const {
        return this->storage.capacity;
    }

private:
    VECTOR(VECTOR const &);
    VECTOR &operator=(VECTOR const &);
};

} /* namespace tb */

#endif

/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

/** @file */
#ifndef VECTOR_H__
#define VECTOR_H__
#include <kernel/result.hh>
#include <new.hh>
#include <stddef.h>

namespace tb {

/** @cond INTERNAL */

namespace detail {

struct VECTOR {
    void *data;
    long len;
    long capacity;

    VECTOR();
    VECTOR(void *data, long len);
    ~VECTOR();
    krnl::RESULT insert(void const *ptr, long insert_index, long item_size);
    void remove_by_index(long index, long item_size);
    void remove_by_item(void const *ptr, long item_size);
    krnl::RESULT push(void const *ptr, long item_size);
    void pop(long item_size);

private:
    VECTOR(VECTOR const &);
    VECTOR &operator=(VECTOR const &);
};

} /* namespace detail */
/** @endcond */

/**
 * Dynamically sized array of `T` items allocated from the kernel heap.
 *
 * Items are copied, shifted, and relocated as raw bytes. Use only types whose
 * values remain valid after bytewise copying and relocation, such as pointers
 * and plain data structures. Constructors and destructors for individual
 * items are not called, and resources referenced by an item are not owned by
 * the vector. The vector itself cannot be copied.
 *
 * @tparam T Bytewise-copyable and bytewise-relocatable item type.
 */
template <typename T>
struct VECTOR {
    detail::VECTOR inner; /**< Type-erased storage owned by this vector. */

    /** Creates an empty vector. */
    VECTOR() {}

    /**
     * Creates a vector by adopting an existing heap-allocated array.
     * @param data Array to own, or NULL for an empty array.
     * @param len Number of items stored in `data`.
     *
     * @note The vector takes ownership of `data` and releases it with
     * `delete[]`. The allocation must be compatible with the kernel allocator;
     * if `data` is NULL, `len` must be zero.
     */
    VECTOR(T *data, long len) : inner(data, len) {}

    /**
     * Transfers this vector's allocation and item count to another vector.
     * Any allocation already owned by the destination is released first.
     * @param another Destination vector.
     *
     * @note After the transfer, this vector is empty and `another` owns the
     * allocation. Moving a vector to itself has no effect.
     */
    void move_to(VECTOR<T> *another) {
        if (another == this) {
            return;
        }
        ::operator delete[](another->inner.data);
        another->inner.data = this->inner.data;
        another->inner.len = this->inner.len;
        another->inner.capacity = this->inner.capacity;
        this->inner.data = NULL;
        this->inner.len = 0;
        this->inner.capacity = 0;
    }

    /**
     * Releases the backing allocation and resets the vector to an empty state.
     * @note Items are not destroyed. Release any resources they own before clearing.
     */
    void clear() {
        ::operator delete[](this->inner.data);
        this->inner.data = NULL;
        this->inner.len = 0;
        this->inner.capacity = 0;
    }

    /**
     * Inserts a copy of an item at the given index.
     * @param ptr Item to copy into the vector.
     * @param insert_idx Insertion index, from zero through `len()`.
     * @return krnl::RESULT_OK on success; otherwise, an error code.
     *
     * @note `ptr` must not point to an item stored in this vector. Insertion
     * may reallocate the backing storage or move existing items, invalidating
     * such a pointer before it is copied.
     */
    krnl::RESULT insert(T const *ptr, long insert_idx) {
        return this->inner.insert(ptr, insert_idx, sizeof(T));
    }

    /**
     * Removes the item at `index`.
     * @param index Item index in `[0, len())`.
     */
    void remove_by_index(long index) {
        return this->inner.remove_by_index(index, sizeof(T));
    }

    /**
     * Removes the item pointed to by `ptr`.
     * @param ptr Address of the item to remove.
     * @note `ptr` must point to an item currently stored in this vector.
     */
    void remove_by_item(T const *ptr) {
        return this->inner.remove_by_item(ptr, sizeof(T));
    }

    /**
     * Appends a copy of an item to the vector.
     * @param ptr Item to copy. It must not point into this vector's storage.
     * @return krnl::RESULT_OK on success; otherwise, an error code.
     */
    krnl::RESULT push(T const *ptr) {
        return this->inner.push(ptr, sizeof(T));
    }

    /** Removes the last item. The vector must not be empty. */
    void pop() {
        return this->inner.pop(sizeof(T));
    }

    /**
     * Returns the item at `index`.
     * @param index Item index in `[0, len())`.
     * @return Mutable reference to the item.
     */
    T &operator[](long index) {
        return ((T *)this->inner.data)[index];
    }

    /**
     * Returns the item at `index`.
     * @param index Item index in `[0, len())`.
     * @return Read-only reference to the item.
     */
    T const &operator[](long index) const {
        return ((T *)this->inner.data)[index];
    }

    /**
     * @return Number of items in the vector.
     */
    long len() const {
        return this->inner.len;
    }

    /**
     * @return Number of items that fit without reallocating.
     */
    long capacity() const {
        return this->inner.capacity;
    }

private:
    VECTOR(VECTOR const &);
    VECTOR &operator=(VECTOR const &);
};

} /* namespace tb */

#endif

/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

/** @file */
#ifndef YJKERNEL_NEW_H__
#define YJKERNEL_NEW_H__
#include <stddef.h>

/** Tag passed to allocation expressions that return NULL on failure. */
struct NOTHROW_T {};
/** Nothrow allocation tag. */
extern NOTHROW_T const NOTHROW;

namespace tb {

namespace heap {

/**
 * Allocates storage for the global allocation operators.
 * @param size Number of bytes to allocate.
 * @return Pointer to the storage, or NULL if allocation fails.
 */
void *malloc(size_t size);

/**
 * Releases storage allocated by `malloc`.
 * @param ptr Storage to release; NULL is ignored.
 */
void free_alloc(void *ptr);

} // namespace heap

} // namespace tb

/**
 * Allocates an object without throwing.
 * @param size Number of bytes to allocate.
 * @param tag Nothrow allocation tag.
 * @return Pointer to storage, or NULL if allocation fails.
 */
void *operator new(size_t size, NOTHROW_T const &tag) throw();

/**
 * Allocates an array without throwing.
 * @param size Number of bytes to allocate.
 * @param tag Nothrow allocation tag.
 * @return Pointer to storage, or NULL if allocation fails.
 */
void *operator new[](size_t size, NOTHROW_T const &tag) throw();

/**
 * Frees storage allocated by the nothrow object allocation function.
 * @param ptr Storage to release.
 */
void operator delete(void *ptr) throw();

/**
 * Frees storage allocated by the nothrow array allocation function.
 * @param ptr Storage to release.
 */
void operator delete[](void *ptr) throw();

/**
 * Matching deallocation for a failed nothrow object construction.
 * @param ptr Storage to release.
 * @param tag Nothrow allocation tag.
 */
void operator delete(void *ptr, NOTHROW_T const &tag) throw();

/**
 * Matching deallocation for a failed nothrow array construction.
 * @param ptr Storage to release.
 * @param tag Nothrow allocation tag.
 */
void operator delete[](void *ptr, NOTHROW_T const &tag) throw();

/**
 * Returns caller-provided storage unchanged for placement construction.
 * @param size Ignored; required by the allocation operator signature.
 * @param storage Caller-provided storage.
 * @return `storage`.
 */
inline void *operator new(size_t size, void *storage) throw() {
    (void)size;
    return storage;
}
/** Matching placement deallocation; does not release caller-owned storage. */
inline void operator delete(void *, void *) throw() {}

#endif

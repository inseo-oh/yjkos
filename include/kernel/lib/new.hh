/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

/** @file */
#ifndef YJKERNEL_KERNEL_NEW_H__
#define YJKERNEL_KERNEL_NEW_H__
#include <stddef.h>

struct NOTHROW_T {};
/** Tag passed to allocation expressions that return NULL on failure. */
extern NOTHROW_T const NOTHROW;

/**
 * Allocates memory without throwing.
 * @param size Number of bytes to allocate.
 * @param tag Nothrow allocation tag.
 * @return Pointer to the allocation, or NULL on failure.
 */
void *operator new(size_t size, NOTHROW_T const &tag) throw();
/**
 * Allocates an array without throwing.
 * @param size Number of bytes to allocate.
 * @param tag Nothrow allocation tag.
 * @return Pointer to the allocation, or NULL on failure.
 */
void *operator new[](size_t size, NOTHROW_T const &tag) throw();
/**
 * Frees memory allocated by the nothrow allocation function.
 * @param ptr Allocation to free.
 */
void operator delete(void *ptr) throw();
/**
 * Frees memory allocated by the nothrow array allocation function.
 * @param ptr Allocation to free.
 */
void operator delete[](void *ptr) throw();
/**
 * Frees memory when a nothrow-allocated object's constructor fails.
 * @param ptr Allocation to free.
 * @param tag Nothrow allocation tag.
 */
void operator delete(void *ptr, NOTHROW_T const &tag) throw();
/**
 * Frees memory when a nothrow-allocated array's constructor fails.
 * @param ptr Allocation to free.
 * @param tag Nothrow allocation tag.
 */
void operator delete[](void *ptr, NOTHROW_T const &tag) throw();

/**
 * Returns caller-provided storage unchanged.
 * @param size Requested size, ignored by placement allocation.
 * @param storage Caller-owned storage to return.
 * @return `storage` unchanged.
 */
inline void *operator new(size_t size, void *storage) throw() {
    return storage;
}

/** Matching placement deallocation; does not release caller-owned storage. */
inline void operator delete(void *, void *) throw() {}

#endif

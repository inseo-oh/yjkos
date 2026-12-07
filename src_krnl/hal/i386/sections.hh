/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

/**
 * @file
 * Linker-defined address boundaries for the i386 kernel image and its sections.
 */
#pragma once
#include <stdint.h>

/** @cond INTERNAL */
extern int __HAL_I386_KERNEL_PHYSICAL_ADDR_BEGIN__;
extern int __HAL_I386_KERNEL_PHYSICAL_ADDR_END__;
extern int __HAL_I386_KERNEL_TEXT_BEGIN__;
extern int __HAL_I386_KERNEL_TEXT_END__;
extern int __HAL_I386_KERNEL_RO_AFTER_EARLY_INIT_BEGIN__;
extern int __HAL_I386_KERNEL_RO_AFTER_EARLY_INIT_END__;
extern int __HAL_I386_KERNEL_VIRTUAL_ADDR_BEGIN__;
extern int __HAL_I386_KERNEL_VIRTUAL_ADDR_END__;
/** @endcond */

namespace krnl {
namespace hal {

/** Start of the kernel image in physical memory. */
int *const physical_addr_begin = &::__HAL_I386_KERNEL_PHYSICAL_ADDR_BEGIN__;
/** Exclusive end address of the kernel image in physical memory. */
int *const physical_addr_end = &::__HAL_I386_KERNEL_PHYSICAL_ADDR_END__;


/** Start of the kernel text section in virtual memory. */
int *const kernel_text_begin = &::__HAL_I386_KERNEL_TEXT_BEGIN__;
/** Exclusive end address of the kernel text section in virtual memory. */
int *const kernel_text_end = &::__HAL_I386_KERNEL_TEXT_END__;


/** Start of the data section made read-only after early initialization. */
int *const kernel_ro_after_early_init_begin = &::__HAL_I386_KERNEL_RO_AFTER_EARLY_INIT_BEGIN__;
/** Exclusive end address of the data section made read-only after early initialization. */
int *const kernel_ro_after_early_init_end = &::__HAL_I386_KERNEL_RO_AFTER_EARLY_INIT_END__;


/** Start of the kernel image in virtual memory. */
int *const kernel_virtual_addr_begin = &::__HAL_I386_KERNEL_VIRTUAL_ADDR_BEGIN__;
/** Exclusive end address of the kernel image in virtual memory. */
int *const kernel_virtual_addr_end = &::__HAL_I386_KERNEL_VIRTUAL_ADDR_END__;

} // namespace hal
} // namespace krnl

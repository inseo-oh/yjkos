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
/** @endcond */

/** Start of the kernel image in physical memory. */
#define HAL_I386__KERNEL_PHYSICAL_ADDR_BEGIN (&__HAL_I386_KERNEL_PHYSICAL_ADDR_BEGIN__)
/** Exclusive end address of the kernel image in physical memory. */
#define HAL_I386__KERNEL_PHYSICAL_ADDR_END (&__HAL_I386_KERNEL_PHYSICAL_ADDR_END__)

/** @cond INTERNAL */
extern int __HAL_I386_KERNEL_TEXT_BEGIN__;
extern int __HAL_I386_KERNEL_TEXT_END__;
/** @endcond */

/** Start of the kernel text section in virtual memory. */
#define HAL_I386__HAL_I386_KERNEL_TEXT_BEGIN (&__HAL_I386_KERNEL_TEXT_BEGIN__)
/** Exclusive end address of the kernel text section in virtual memory. */
#define HAL_I386__HAL_I386_KERNEL_TEXT_END (&__HAL_I386_KERNEL_TEXT_END__)

/** @cond INTERNAL */
extern int __HAL_I386_KERNEL_RO_AFTER_EARLY_INIT_BEGIN__;
extern int __HAL_I386_KERNEL_RO_AFTER_EARLY_INIT_END__;
/** @endcond */

/** Start of the data section made read-only after early initialization. */
#define HAL_I386__KERNEL_RO_AFTER_EARLY_INIT_BEGIN (&__HAL_I386_KERNEL_RO_AFTER_EARLY_INIT_BEGIN__)
/** Exclusive end address of the data section made read-only after early initialization. */
#define HAL_I386__KERNEL_RO_AFTER_EARLY_INIT_END (&__HAL_I386_KERNEL_RO_AFTER_EARLY_INIT_END__)

/** @cond INTERNAL */
extern int __HAL_I386_KERNEL_VIRTUAL_ADDR_BEGIN__;
extern int __HAL_I386_KERNEL_VIRTUAL_ADDR_END__;
/** @endcond */

/** Start of the kernel image in virtual memory. */
#define HAL_I386_KERNEL_VIRTUAL_ADDR_BEGIN (&__HAL_I386_KERNEL_VIRTUAL_ADDR_BEGIN__)
/** Exclusive end address of the kernel image in virtual memory. */
#define HAL_I386_KERNEL_VIRTUAL_ADDR_END (&__HAL_I386_KERNEL_VIRTUAL_ADDR_END__)

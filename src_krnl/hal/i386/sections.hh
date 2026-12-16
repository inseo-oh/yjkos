/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

#pragma once
#include <stdint.h>

extern int __HAL_I386_KERNEL_PHYSICAL_ADDR_BEGIN__;
extern int __HAL_I386_KERNEL_PHYSICAL_ADDR_END__;
extern int __HAL_I386_KERNEL_TEXT_BEGIN__;
extern int __HAL_I386_KERNEL_TEXT_END__;
extern int __HAL_I386_KERNEL_RO_AFTER_EARLY_INIT_BEGIN__;
extern int __HAL_I386_KERNEL_RO_AFTER_EARLY_INIT_END__;
extern int __HAL_I386_KERNEL_VIRTUAL_ADDR_BEGIN__;
extern int __HAL_I386_KERNEL_VIRTUAL_ADDR_END__;

namespace krnl {

namespace hal {

int *const kernel_phys_begin = &::__HAL_I386_KERNEL_PHYSICAL_ADDR_BEGIN__;
int *const kernel_phys_end = &::__HAL_I386_KERNEL_PHYSICAL_ADDR_END__;

int *const kernel_text_begin = &::__HAL_I386_KERNEL_TEXT_BEGIN__;
int *const kernel_text_end = &::__HAL_I386_KERNEL_TEXT_END__;

int *const kernel_ro_after_early_init_begin = &::__HAL_I386_KERNEL_RO_AFTER_EARLY_INIT_BEGIN__;
int *const kernel_ro_after_early_init_end = &::__HAL_I386_KERNEL_RO_AFTER_EARLY_INIT_END__;

int *const kernel_virt_begin = &::__HAL_I386_KERNEL_VIRTUAL_ADDR_BEGIN__;
int *const kernel_virt_end = &::__HAL_I386_KERNEL_VIRTUAL_ADDR_END__;

} // namespace hal

} // namespace krnl

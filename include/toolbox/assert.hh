/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef YJKOS_TOOLBOX_ASSERT_HH__
#define YJKOS_TOOLBOX_ASSERT_HH__
#include <toolbox/base.hh>

namespace tb {

namespace assert {

void fail(char const *expr, char const *file, int line);

/**
 * Stops execution if `expr` evaluates to false.
 * @param expr Expression to test.
 */
#define tb_assert(expr) \
    ((expr) ? (void)0 : tb::assert::fail(#expr, __FILE__, __LINE__))

} // namespace assert

} // namespace tb

#endif

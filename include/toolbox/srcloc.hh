/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef YJKOS_TOOLBOX_SRCLOC_HH__
#define YJKOS_TOOLBOX_SRCLOC_HH__

namespace tb {

/** File, function, and line information for a source location. */
struct SOURCE_LOCATION {
    char const *file_name; /**< Name of the source file. */
    char const *func_name; /**< Name of the function. */
    int line;              /**< Line number in the source file. */
};

} // namespace tb

#endif

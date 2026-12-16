/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef YJKOS_TOOLBOX_SRCLOC_HH__
#define YJKOS_TOOLBOX_SRCLOC_HH__

namespace tb {

struct SRC_LOC {
    char const *file_name;
    char const *func_name;
    int line;
};

} // namespace tb

#endif

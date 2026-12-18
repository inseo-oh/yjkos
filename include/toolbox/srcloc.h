// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once

typedef struct SRC_LOC {
    char const *file_name;
    char const *func_name;
    int line;
} SRC_LOC;

#define src_loc() ((SRC_LOC){.file_name = __FILE__, .func_name = __func__, .line = __LINE__})

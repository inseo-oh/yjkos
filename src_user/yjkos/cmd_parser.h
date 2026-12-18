// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
#pragma once

#include "command/cmds.h"
#include <kernel/result.h>
#include <stddef.h>
#include <stdbool.h>
#include <vector.h>

typedef enum PARAM_TYPE {
    PARAM_TYPE_VALUE,
    PARAM_TYPE_SWITCH,
    PARAM_TYPE_OPTIONAL,
    PARAM_TYPE_DELIM
} PARAM_TYPE;

typedef struct PARAM PARAM;
typedef VECTOR(PARAM *) PARAM_LIST;

typedef struct PARAM_VTABLE {
    PARAM_TYPE (*param_type)(PARAM const *self);
    char const *(*text_value)(PARAM const *self);
    bool (*is_set)(PARAM const *self);
    char (*switch_char)(PARAM const *self);
    PARAM_LIST const *(*get_parsed_inner_args)(PARAM const *self);
    void (*destroy)(PARAM *self);
} PARAM_VTABLE;

struct PARAM {
    PARAM_VTABLE const *vtable;
    char *help;
};

void param_destroy(PARAM *self);
void param_list_destroy(PARAM_LIST *self);
RESULT parse_fmt(PARAM_LIST *params_out, char const *help_str);
RESULT parse_args(ARG_LIST const *raw_args, PARAM_LIST *params);

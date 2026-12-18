// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once
#include <kernel/diagsh.h>
#include <kernel/result.h>
#include <stddef.h>
#include <vector.h>

typedef struct SUGGESTION {
    char *value;
    char const *help;
} SUGGESTION;
typedef struct SUGGESTION_VECTOR {
    SUGGESTION *data;
    long len;
    long capacity;
} SUGGESTION_VECTOR;

typedef struct ARG_LIST {
    VECTOR(char *) values;
} ARG_LIST;
void arg_list_init(ARG_LIST *self);
void arg_list_destroy(ARG_LIST *self);
RESULT arg_list_append_owned(ARG_LIST *self, char *value);
char *arg_list_at(ARG_LIST const *self, long idx);

typedef struct COMPLETION_PROVIDER {
    void (*choices)(SUGGESTION_VECTOR *suggestions_out, void *completion_ctx);
} COMPLETION_PROVIDER;

typedef struct CMD {
    char const *name;
    char const *help;

    // clang-format off
    RESULT (*param)(COMPLETION_PROVIDER **completion_provider_out, ARG_LIST const *args, long arg_idx);
    // clang-format on

    void (*execute)(ARG_LIST const *args);
} CMD;

typedef struct KEYWORD {
    char const *name;
    char const *help;
} KEYWORD;

RESULT make_keyword_param(COMPLETION_PROVIDER **completion_provider_out, KEYWORD const *keywords, long keywords_len);

extern CMD dsh_reboot;
extern CMD dsh_show;

/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef YJKERNEL_KERNEL_DIAGSHELL_CMDS_H__
#define YJKERNEL_KERNEL_DIAGSHELL_CMDS_H__
#include <kernel/diagshell.h>
#include <kernel/kernel.h>

typedef struct {
    char *value;
    char const *help;
} SUGGESTION;

typedef struct {
    void (*choices)(SUGGESTION **sugg_out, long *sugg_len_out, void *self_);
} COMPLETABLE_HEADER;

typedef struct {
    char const *name;
    char const *help;
    /* NOTE: If there is no parameter at that index, RESULT_OK should be returned with *param_out set to NULL. */
    RESULT (*parameter)(COMPLETABLE_HEADER **param_out, char **args, long args_len, long arg_index);
    void (*execute)(char *args[], long args_len);
} COMMAND;

typedef struct {
    char const *name;
    char const *help;
} KEYWORD;

RESULT diagshell_keyword_parameter__(COMPLETABLE_HEADER **compl_out, KEYWORD const *keywords, long keywords_len);
#define keyword_parameter(_compl_out, _keywords) diagshell_keyword_parameter__((_compl_out), (_keywords), sizeof(_keywords) / sizeof(*(_keywords)))

extern COMMAND diagshell_reboot;
extern COMMAND diagshell_show;

#endif

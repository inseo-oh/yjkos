/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "diagshell_cmds.hh"
#include <kernel/diagshell.hh>
#include <kernel/hal.hh>
#include <kernel/kernel.hh>
#include <kernel/lib.hh>
#include <stddef.h>
#include <toolbox.hh>

static COMMAND const *s_commands[] = {
    &diagshell_reboot,
    &diagshell_show,
};

/******************************************************************************/

typedef struct {
    COMPLETABLE_HEADER completable_header;
    KEYWORD const *keywords;
    long keywords_len;
} KEYWORD_PARAMETER;

static void keyword_parameter_choices(SUGGESTION **sugg_out, long *sugg_len_out, void *self_) {
    KEYWORD_PARAMETER *self = static_cast<KEYWORD_PARAMETER *>(self_);
    SUGGESTION *sugg = static_cast<SUGGESTION *>(kcalloc(sizeof(*sugg), self->keywords_len));
    long sugg_len = self->keywords_len;
    if (sugg == NULL) {
        sugg_len = 0;
    } else {
        for (long i = 0; i < self->keywords_len; i++) {
            sugg[i].value = kstrdup(self->keywords[i].name);
            sugg[i].help = self->keywords[i].help;
        }
    }
    *sugg_out = sugg;
    *sugg_len_out = sugg_len;
}
RESULT diagshell_keyword_parameter__(COMPLETABLE_HEADER **compl_out, KEYWORD const *keywords, long keywords_len) {
    KEYWORD_PARAMETER *param = static_cast<KEYWORD_PARAMETER *>(kmalloc(sizeof(*param)));
    if (param == NULL) {
        return RESULT_ERR_NOT_ENOUGH_MEMORY;
    }
    param->completable_header.choices = keyword_parameter_choices;
    param->keywords = keywords;
    param->keywords_len = keywords_len;
    *compl_out = &param->completable_header;
    return RESULT_OK;
}

/******************************************************************************/

typedef struct {
    COMPLETABLE_HEADER completable_header;
    COMMAND const **commands;
    long commands_len;
} COMMAND_NAME_COMPLETION;

static void command_name_completion_choices(SUGGESTION **sugg_out, long *sugg_len_out, void *self_) {
    COMMAND_NAME_COMPLETION *self = static_cast<COMMAND_NAME_COMPLETION *>(self_);
    SUGGESTION *sugg = static_cast<SUGGESTION *>(kcalloc(sizeof(*sugg), self->commands_len));
    long sugg_len = self->commands_len;
    if (sugg == NULL) {
        sugg_len = 0;
    } else {
        for (long i = 0; i < self->commands_len; i++) {
            sugg[i].value = kstrdup(self->commands[i]->name);
            sugg[i].help = self->commands[i]->help;
        }
    }
    *sugg_out = sugg;
    *sugg_len_out = sugg_len;
}
static COMMAND_NAME_COMPLETION command_name_completion__(COMMAND const **commands, long commands_len) {
    COMMAND_NAME_COMPLETION complt;
    complt.commands = commands,
    complt.commands_len = commands_len,
    complt.completable_header.choices = command_name_completion_choices;
    return complt;
}

/******************************************************************************/

typedef struct {
    char const *str;
    long len;
} TOKEN;

static RESULT candidates_for_token(SUGGESTION **sugg_out, long *sugg_len_out, TOKEN const *input, COMPLETABLE_HEADER *complt, void *self_) {
    SUGGESTION *sugg, *res_sugg;
    long sugg_len, res_sugg_len;
    RESULT res;

    complt->choices(&sugg, &sugg_len, self_);
    res_sugg = static_cast<SUGGESTION *>(kcalloc(sizeof(*res_sugg), sugg_len));
    res_sugg_len = 0;
    if (res_sugg == NULL) {
        res = RESULT_ERR_NOT_ENOUGH_MEMORY;
        goto out;
    }
    for (long i = 0; i < sugg_len; i++) {
        if (tb_strncmp(sugg[i].value, input->str, input->len) == 0) {
            res_sugg[res_sugg_len] = sugg[i];
            sugg[i].value = NULL;
            res_sugg_len++;
        }
    }
    if (res_sugg_len != 0) {
        res_sugg = static_cast<SUGGESTION *>(krealloc_array(res_sugg, sizeof(*res_sugg), res_sugg_len));
        if (res_sugg == NULL) {
            res = RESULT_ERR_NOT_ENOUGH_MEMORY;
            goto out;
        }
    }
    res = RESULT_OK;
out:
    for (long i = 0; i < sugg_len; i++) {
        kfree(sugg[i].value);
    }
    kfree(sugg);
    *sugg_out = res_sugg;
    *sugg_len_out = res_sugg_len;
    return res;
}
static RESULT try_autocomplete_for_token(SUGGESTION *sugg_out, TOKEN const *input, COMPLETABLE_HEADER *complt, void *self_) {
    SUGGESTION *sugg = NULL;
    long sugg_len = 0;
    RESULT res = candidates_for_token(&sugg, &sugg_len, input, complt, self_);
    if (res != RESULT_OK) {
        goto out;
    } else if (sugg_len == 0) {
        res = RESULT_ERR_DSH_INVALID_NAME_OR_ARGS;
        goto out;
    } else if (sugg_len != 1) {
        res = RESULT_ERR_DSH_AMBIGUOUS_COMMAND;
        goto out;
    }
    *sugg_out = *sugg;
    sugg->value = NULL;
    res = RESULT_OK;
out:
    for (long i = 0; i < sugg_len; i++) {
        kfree(sugg[i].value);
    }
    kfree(sugg);
    return res;
}

static RESULT push_str(char **str, char const *s) {
    char *old_str = *str;
    size_t old_strlen = 0;
    if (old_str != NULL) {
        old_strlen = tb_strlen(old_str);
    }
    size_t push_strlen = tb_strlen(s);
    char *new_str = static_cast<char *>(krealloc(old_str, old_strlen + push_strlen + 1));
    if (new_str == NULL) {
        return RESULT_ERR_NOT_ENOUGH_MEMORY;
    }
    tb_memcpy(&new_str[old_strlen], s, push_strlen);
    size_t new_len = old_strlen + push_strlen;
    new_str[new_len] = 0;
    *str = new_str;
    return RESULT_OK;
}
static RESULT push_char(char **str, char c) {
    char *old_str = *str;
    size_t old_strlen = tb_strlen(old_str);
    char *new_str = static_cast<char *>(krealloc(old_str, old_strlen + 2));
    if (new_str == NULL) {
        return RESULT_ERR_NOT_ENOUGH_MEMORY;
    }
    new_str[old_strlen] = c;
    new_str[old_strlen + 1] = 0;
    *str = new_str;
    return RESULT_OK;
}
static bool is_empty_trimmed(const char *str) {
    while (*str != '\0') {
        if (*str != ' ') {
            return false;
        }
        str++;
    }
    return true;
}

/******************************************************************************/

static char *s_command_buf;

#define command_name_completion() command_name_completion__(s_commands, sizeof(s_commands) / sizeof(*s_commands))

static RESULT push_command_buf_char(char c) {
    enter_critical_section();
    RESULT res = push_char(&s_command_buf, c);
    leave_critical_section();
    return res;
}
static RESULT push_command_buf_str(char const *str) {
    enter_critical_section();
    RESULT res = push_str(&s_command_buf, str);
    leave_critical_section();
    return res;
}
static void pop_command_buf_char(void) {
    enter_critical_section();
    size_t old_strlen = tb_strlen(s_command_buf);
    s_command_buf[old_strlen - 1] = 0;
    leave_critical_section();
}
static void reset_command_buf(void) {
    kfree(s_command_buf);
    s_command_buf = static_cast<char *>(kmalloc(1));
    tb_assert(s_command_buf != NULL);
}
static RESULT command_tokens(TOKEN **tokens_out, long *tokens_len_out) {
    enter_critical_section();
    RESULT res;
    TOKEN *res_tokens = NULL;
    long res_tokens_len = 0;
    char const *next = s_command_buf;
    while (next != NULL) {
        while (*next == ' ') {
            next++;
        }
        char const *token_str = next;
        long token_len;
        char *next_space = tb_strchr(next, ' ');
        if (next_space == NULL) {
            token_len = tb_strlen(next);
        } else {
            token_len = next_space - next;
        }
        TOKEN *new_tokens = static_cast<TOKEN *>(krealloc_array(res_tokens, sizeof(*new_tokens), res_tokens_len + 1));
        if (new_tokens == NULL) {
            res = RESULT_ERR_NOT_ENOUGH_MEMORY;
            goto out;
        }
        res_tokens = new_tokens;
        res_tokens_len++;
        res_tokens[res_tokens_len - 1].str = token_str;
        res_tokens[res_tokens_len - 1].len = token_len;
        next = next_space;
    }
    *tokens_out = res_tokens;
    *tokens_len_out = res_tokens_len;
    res = RESULT_OK;
out:
    if (res != RESULT_OK) {
        kfree(res_tokens);
    }
    leave_critical_section();
    return res;
}
static RESULT candidates(SUGGESTION **sugg_out, long *sugg_len_out) {
    enter_critical_section();
    RESULT res;
    TOKEN *tokens = NULL;
    long tokens_len;
    char **args = NULL;
    long args_len = 0;
    long param_idx = 0;
    COMMAND const *command = NULL;
    res = command_tokens(&tokens, &tokens_len);
    if (res != RESULT_OK) {
        goto out;
    }
    if (tokens_len < 2) {
        /* Return command suggestions */
        COMMAND_NAME_COMPLETION complt = command_name_completion();
        res = candidates_for_token(sugg_out, sugg_len_out, &tokens[0], &complt.completable_header, &complt);
        goto out;
    }
    {
        SUGGESTION cmd_sugg;
        COMMAND_NAME_COMPLETION complt = command_name_completion();
        res = try_autocomplete_for_token(&cmd_sugg, &tokens[0], &complt.completable_header, &complt);
        if (res != RESULT_OK) {
            goto out;
        }
        for (size_t i = 0; i < sizeof(s_commands) / sizeof(*s_commands); i++) {
            if (tb_strcmp(s_commands[i]->name, cmd_sugg.value) == 0) {
                command = s_commands[i];
                break;
            }
        }
        tb_assert(command != NULL);
        kfree(cmd_sugg.value);
    }
    /* Autocomplete command except the last component */
    param_idx = 0;
    args = static_cast<char **>(kcalloc(sizeof(*args), tokens_len - 1));
    if (args == NULL) {
        res = RESULT_ERR_NOT_ENOUGH_MEMORY;
        goto out;
    }
    while (param_idx + 1 < tokens_len - 1) {
        COMPLETABLE_HEADER *param;
        res = command->parameter(&param, args, args_len, param_idx);
        if (res != RESULT_OK) {
            goto out;
        }
        if (param == NULL) {
            break;
        }
        SUGGESTION arg_sugg = {0, NULL};
        res = try_autocomplete_for_token(&arg_sugg, &tokens[param_idx + 1], param, param);
        if (res != RESULT_OK) {
            goto out;
        }
        args[args_len] = arg_sugg.value;
        args_len++;
        param_idx++;
    }
    COMPLETABLE_HEADER *param;
    res = command->parameter(&param, args, args_len, param_idx);
    if (res != RESULT_OK) {
        goto out;
    }
    if (param != NULL) {
        SUGGESTION *sugg;
        long sugg_len;
        res = candidates_for_token(&sugg, &sugg_len, &tokens[tokens_len - 1], param, param);
        *sugg_out = sugg;
        *sugg_len_out = sugg_len;
    } else {
        *sugg_out = NULL;
        *sugg_len_out = 0;
    }
out:
    for (long i = 0; i < args_len; i++) {
        kfree(args[i]);
    }
    kfree(args);
    kfree(tokens);
    leave_critical_section();
    return res;
}
static RESULT try_autocomplete(char **str_out) {
    enter_critical_section();
    RESULT res;
    TOKEN *tokens = NULL;
    long tokens_len;
    char **args = NULL;
    long args_len = 0;
    char *str = NULL;
    long param_idx = 0;
    COMMAND const *command = NULL;
    res = command_tokens(&tokens, &tokens_len);
    if (res != RESULT_OK) {
        goto out;
    }
    {
        SUGGESTION cmd_sugg;
        COMMAND_NAME_COMPLETION complt = command_name_completion();
        res = try_autocomplete_for_token(&cmd_sugg, &tokens[0], &complt.completable_header, &complt);
        if (res != RESULT_OK) {
            goto out;
        }
        for (size_t i = 0; i < sizeof(s_commands) / sizeof(*s_commands); i++) {
            if (tb_strcmp(s_commands[i]->name, cmd_sugg.value) == 0) {
                command = s_commands[i];
                break;
            }
        }
        tb_assert(command != NULL);
        kfree(cmd_sugg.value);
    }
    if (1 < tokens_len) {
        args = static_cast<char **>(kcalloc(sizeof(*args), tokens_len - 1));
        if (args == NULL) {
            res = RESULT_ERR_NOT_ENOUGH_MEMORY;
            goto out;
        }
    }
    while (param_idx + 1 < tokens_len) {
        tb_assert(args != NULL);
        COMPLETABLE_HEADER *param;
        res = command->parameter(&param, args, args_len, param_idx);
        if (res != RESULT_OK) {
            goto out;
        }
        if (param == NULL) {
            break;
        }
        SUGGESTION arg_sugg = {0, NULL};
        res = try_autocomplete_for_token(&arg_sugg, &tokens[param_idx + 1], param, param);
        if (res != RESULT_OK) {
            goto out;
        }
        args[args_len] = arg_sugg.value;
        args_len++;
        param_idx++;
    }

    res = push_str(&str, command->name);
    if (res != RESULT_OK) {
        kfree(str);
        goto out;
    }

    for (long i = 0; i < args_len; i++) {
        res = push_char(&str, ' ');
        if (res != RESULT_OK) {
            kfree(str);
            goto out;
        }
        res = push_str(&str, args[i]);
        if (res != RESULT_OK) {
            kfree(str);
            goto out;
        }
    }
    *str_out = str;
out:
    for (long i = 0; i < args_len; i++) {
        kfree(args[i]);
    }
    kfree(args);
    kfree(tokens);
    leave_critical_section();
    return res;
}
static RESULT execute(void) {
    enter_critical_section();
    RESULT res;
    TOKEN *tokens = NULL;
    long tokens_len;
    char **args = NULL;
    long args_len = 0;
    long param_idx = 0;
    COMMAND const *command = NULL;
    res = command_tokens(&tokens, &tokens_len);
    if (res != RESULT_OK) {
        goto out;
    }
    {
        SUGGESTION cmd_sugg;
        COMMAND_NAME_COMPLETION complt = command_name_completion();
        res = try_autocomplete_for_token(&cmd_sugg, &tokens[0], &complt.completable_header, &complt);
        if (res != RESULT_OK) {
            goto out;
        }
        for (size_t i = 0; i < sizeof(s_commands) / sizeof(*s_commands); i++) {
            if (tb_strcmp(s_commands[i]->name, cmd_sugg.value) == 0) {
                command = s_commands[i];
                break;
            }
        }
        tb_assert(command != NULL);
        kfree(cmd_sugg.value);
    }
    if (1 < tokens_len) {
        args = static_cast<char **>(kcalloc(sizeof(*args), tokens_len - 1));
        if (args == NULL) {
            res = RESULT_ERR_NOT_ENOUGH_MEMORY;
            goto out;
        }
    }
    while (param_idx + 1 < tokens_len) {
        tb_assert(args != NULL);
        TOKEN const *token = &tokens[param_idx + 1];
        args[args_len] = static_cast<char *>(kmalloc(token->len + 1));
        if (args[args_len] == NULL) {
            res = RESULT_ERR_NOT_ENOUGH_MEMORY;
            goto out;
        }
        tb_memcpy(args[args_len], token->str, token->len);
        args[args_len][token->len] = 0;
        param_idx++;
        args_len++;
    }
    command->execute(args, args_len);
out:
    for (long i = 0; i < args_len; i++) {
        kfree(args[i]);
    }
    kfree(args);
    kfree(tokens);
    leave_critical_section();
    return res;
}
static RESULT prompt(void) {
    RESULT res;
    tb_printf("diag> %s", s_command_buf);
    while (1) {
        int c = hal_console_read();
        switch (c) {
        case '\r':
            tb_printf("\n");
            if (!is_empty_trimmed(s_command_buf)) {
                char *completed_str = NULL;
                res = try_autocomplete(&completed_str);
                if (res != RESULT_OK) {
                    reset_command_buf();
                    return res;
                }
                kfree(s_command_buf);
                s_command_buf = completed_str;
                res = execute();
                reset_command_buf();
                return res;
            }
            return RESULT_OK;
        case '\t': {
            SUGGESTION *sugg = NULL;
            long sugg_len = 0;
            res = candidates(&sugg, &sugg_len);
            if (res != RESULT_OK) {
                return res;
            }
            if (sugg_len == 1) {
                TOKEN *tokens = NULL;
                long tokens_len;
                res = command_tokens(&tokens, &tokens_len);
                if (res != RESULT_OK) {
                    goto tab_compl_done;
                }
                /* NOTE: Last token would end at the end of string, so no need for TOKEN::len */
                char const *last_comp = tokens[tokens_len - 1].str;
                size_t last_comp_len = tb_strlen(last_comp);
                char const *remaining = &sugg[0].value[last_comp_len];
                push_command_buf_str(remaining);
                tb_printf("%s", remaining);
            } else if (0 < sugg_len) {
                tb_printf("\n");
                size_t max_len = 0;
                for (long i = 0; i < sugg_len; i++) {
                    size_t l = tb_strlen(sugg[i].value);
                    if (max_len < l) {
                        max_len = l;
                    }
                }
                for (long i = 0; i < sugg_len; i++) {
                    tb_printf(" %-*s - %s\n", (int)max_len, sugg[i].value, sugg[i].help);
                }
            }
            res = RESULT_OK;
        tab_compl_done:
            for (long i = 0; i < sugg_len; i++) {
                kfree(sugg[i].value);
            }
            kfree(sugg);
            if (res != RESULT_OK) {
                return res;
            }
            if (sugg_len == 1) {
                break;
            } else {
                return RESULT_OK;
            }
        }
        case '\x7f':
            if (s_command_buf[0] != 0) {
                pop_command_buf_char();
                tb_printf("\x08 \x08");
            }
            break;
        default:
            tb_printf("%c", c);
            push_command_buf_char(c);
            break;
        }
    }
    return RESULT_OK;
}
void diagshell(void) {
    reset_command_buf();
    while (1) {
        RESULT res = prompt();
        if (res != RESULT_OK) {
            tb_printf("KNL-%lX: %s\n", (long)res, kstrerror(res));
        }
    }
}
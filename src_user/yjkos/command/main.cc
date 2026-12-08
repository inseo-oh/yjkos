/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "../kbd.hh"
#include "../ps2.hh"
#include "cmds.hh"
#include "command.hh"
#include "user/term.hh"
#include <kernel/core.hh>
#include <kernel/result.hh>
#include <new.hh>
#include <stddef.h>
#include <toolbox/assert.hh>
#include <toolbox/base.hh>
#include <toolbox/memory.hh>
#include <toolbox/string.hh>
#include <vector.hh>

static COMMAND const *s_commands[] = {
    &diagshell_reboot,
};

/******************************************************************************/

struct KEYWORD_PARAMETER {
    COMPLETABLE_HEADER completable_header;
    KEYWORD const *keywords;
    long keywords_len;
};

static void keyword_parameter_choices(tb::VECTOR<SUGGESTION> *sugg_out, void *self_) {
    KEYWORD_PARAMETER *self = static_cast<KEYWORD_PARAMETER *>(self_);
    SUGGESTION *sugg = new (NOTHROW) SUGGESTION[self->keywords_len];
    long sugg_len = self->keywords_len;
    if (sugg == NULL) {
        sugg_len = 0;
    } else {
        for (long i = 0; i < self->keywords_len; i++) {
            sugg[i].value = tb::string::strdup(self->keywords[i].name);
            sugg[i].help = self->keywords[i].help;
        }
    }
    tb::VECTOR<SUGGESTION> res(sugg, sugg_len);
    res.move_to(sugg_out);
}
krnl::RESULT diagshell_keyword_parameter__(COMPLETABLE_HEADER **compl_out, KEYWORD const *keywords, long keywords_len) {
    KEYWORD_PARAMETER *param = new (NOTHROW) KEYWORD_PARAMETER;
    if (param == NULL) {
        return krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
    }
    param->completable_header.choices = keyword_parameter_choices;
    param->keywords = keywords;
    param->keywords_len = keywords_len;
    *compl_out = &param->completable_header;
    return krnl::RESULT_OK;
}

/******************************************************************************/

struct COMMAND_NAME_COMPLETION {
    COMPLETABLE_HEADER completable_header;
    COMMAND const **commands;
    long commands_len;
};

static void command_name_completion_choices(tb::VECTOR<SUGGESTION> *sugg_out, void *self_) {
    COMMAND_NAME_COMPLETION *self = static_cast<COMMAND_NAME_COMPLETION *>(self_);
    SUGGESTION *sugg = new (NOTHROW) SUGGESTION[self->commands_len];
    long sugg_len = self->commands_len;
    if (sugg == NULL) {
        sugg_len = 0;
    } else {
        for (long i = 0; i < self->commands_len; i++) {
            sugg[i].value = tb::string::strdup(self->commands[i]->name);
            sugg[i].help = self->commands[i]->help;
        }
    }
    tb::VECTOR<SUGGESTION> res(sugg, sugg_len);
    res.move_to(sugg_out);
}
static COMMAND_NAME_COMPLETION command_name_completion__(COMMAND const **commands, long commands_len) {
    COMMAND_NAME_COMPLETION complt;
    complt.commands = commands,
    complt.commands_len = commands_len,
    complt.completable_header.choices = command_name_completion_choices;
    return complt;
}

/******************************************************************************/

struct TOKEN {
    char const *str;
    long len;
};

ARG_LIST::ARG_LIST() {}
ARG_LIST::~ARG_LIST() {
    for (long i = 0; i < this->values.len(); i++) {
        delete[] this->values[i];
    }
}
krnl::RESULT ARG_LIST::append_owned(char *value) {
    tb_assert(value != NULL);
    krnl::RESULT res = this->values.push(&value);
    if (res != krnl::RESULT_OK) {
        delete[] value;
    }
    return res;
}
char *ARG_LIST::operator[](long index) const {
    return this->values[index];
}
long ARG_LIST::len() const {
    return this->values.len();
}

static krnl::RESULT candidates_for_token(tb::VECTOR<SUGGESTION> *sugg_out, TOKEN const *input, COMPLETABLE_HEADER *complt, void *self_) {
    krnl::RESULT res;

    tb::VECTOR<SUGGESTION> sugg;
    complt->choices(&sugg, self_);
    tb::VECTOR<SUGGESTION> res_sugg;
    for (long i = 0; i < sugg.len(); i++) {
        if (tb::string::strncmp(sugg[i].value, input->str, input->len) == 0) {
            res = res_sugg.push(&sugg[i]);
            if (res != krnl::RESULT_OK) {
                goto out;
            }
            sugg[i].value = NULL;
        }
    }
    res = krnl::RESULT_OK;
out:
    res_sugg.move_to(sugg_out);
    return res;
}
static krnl::RESULT try_autocomplete_for_token(SUGGESTION *sugg_out, TOKEN const *input, COMPLETABLE_HEADER *complt, void *self_) {
    tb::VECTOR<SUGGESTION> sugg;
    krnl::RESULT res = candidates_for_token(&sugg, input, complt, self_);
    if (res != krnl::RESULT_OK) {
        goto out;
    } else if (sugg.len() == 0) {
        res = krnl::RESULT_ERR_DSH_INVALID_NAME_OR_ARGS;
        goto out;
    } else if (sugg.len() != 1) {
        res = krnl::RESULT_ERR_DSH_AMBIGUOUS_COMMAND;
        goto out;
    }
    *sugg_out = sugg[0];
    sugg[0].value = NULL;
    res = krnl::RESULT_OK;
out:
    for (long i = 0; i < sugg.len(); i++) {
        delete[] sugg[i].value;
    }
    return res;
}

static krnl::RESULT push_str(char **str, char const *s) {
    char *old_str = *str;
    size_t old_strlen = 0;
    if (old_str != NULL) {
        old_strlen = tb::string::strlen(old_str);
    }
    size_t push_strlen = tb::string::strlen(s);
    char *new_str = new (NOTHROW) char[old_strlen + push_strlen + 1];
    if (new_str == NULL) {
        return krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
    }
    if (old_str != NULL) {
        tb::memory::copy(new_str, old_str, old_strlen);
        delete[] old_str;
    }
    tb::memory::copy(&new_str[old_strlen], s, push_strlen);
    size_t new_len = old_strlen + push_strlen;
    new_str[new_len] = 0;
    *str = new_str;
    return krnl::RESULT_OK;
}
static krnl::RESULT push_char(char **str, char c) {
    char *old_str = *str;
    size_t old_strlen = tb::string::strlen(old_str);
    char *new_str = new (NOTHROW) char[old_strlen + 2];
    if (new_str == NULL) {
        return krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
    }
    for (size_t i = 0; i <= old_strlen; i++) {
        new_str[i] = old_str[i];
    }
    delete[] old_str;
    new_str[old_strlen] = c;
    new_str[old_strlen + 1] = 0;
    *str = new_str;
    return krnl::RESULT_OK;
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

static inline COMMAND_NAME_COMPLETION command_name_completion() {
    return command_name_completion__(s_commands, sizeof(s_commands) / sizeof(*s_commands));
}

static krnl::RESULT push_command_buf_char(char c) {
    krnl::RESULT res = push_char(&s_command_buf, c);
    return res;
}
static krnl::RESULT push_command_buf_str(char const *str) {
    krnl::RESULT res = push_str(&s_command_buf, str);
    return res;
}
static void pop_command_buf_char(void) {
    size_t old_strlen = tb::string::strlen(s_command_buf);
    s_command_buf[old_strlen - 1] = 0;
}
static void reset_command_buf(void) {
    delete[] s_command_buf;
    s_command_buf = new (NOTHROW) char[1];
    tb_assert(s_command_buf != NULL);
}
static krnl::RESULT command_tokens(tb::VECTOR<TOKEN> *tokens_out) {
    krnl::RESULT res;
    tb::VECTOR<TOKEN> res_tokens;
    char const *next = s_command_buf;
    while (next != NULL) {
        while (*next == ' ') {
            next++;
        }
        char const *token_str = next;
        long token_len;
        char *next_space = tb::string::strchr(next, ' ');
        if (next_space == NULL) {
            token_len = tb::string::strlen(next);
        } else {
            token_len = next_space - next;
        }
        TOKEN token;
        token.str = token_str;
        token.len = token_len;
        res = res_tokens.push(&token);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        next = next_space;
    }
    res_tokens.move_to(tokens_out);
    res = krnl::RESULT_OK;
out:

    return res;
}
static krnl::RESULT candidates(tb::VECTOR<SUGGESTION> *sugg_out) {
    krnl::RESULT res;
    ARG_LIST args;
    long param_idx = 0;
    COMMAND const *command = NULL;
    tb::VECTOR<TOKEN> tokens;
    tb::VECTOR<SUGGESTION> sugg;
    res = command_tokens(&tokens);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    if (tokens.len() < 2) {
        /* Return command suggestions */
        COMMAND_NAME_COMPLETION complt = command_name_completion();
        res = candidates_for_token(sugg_out, &tokens[0], &complt.completable_header, &complt);
        goto out;
    }
    {
        SUGGESTION cmd_sugg;
        cmd_sugg.value = NULL;
        COMMAND_NAME_COMPLETION complt = command_name_completion();
        res = try_autocomplete_for_token(&cmd_sugg, &tokens[0], &complt.completable_header, &complt);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        for (size_t i = 0; i < sizeof(s_commands) / sizeof(*s_commands); i++) {
            if (tb::string::strcmp(s_commands[i]->name, cmd_sugg.value) == 0) {
                command = s_commands[i];
                break;
            }
        }
        tb_assert(command != NULL);
        delete[] cmd_sugg.value;
    }
    /* Autocomplete command except the last component */
    param_idx = 0;
    while (param_idx + 1 < tokens.len() - 1) {
        COMPLETABLE_HEADER *param;
        res = command->parameter(&param, args, param_idx);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        if (param == NULL) {
            break;
        }
        SUGGESTION arg_sugg = {0, NULL};
        res = try_autocomplete_for_token(&arg_sugg, &tokens[param_idx + 1], param, param);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        res = args.append_owned(arg_sugg.value);
        arg_sugg.value = NULL;
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        param_idx++;
    }
    COMPLETABLE_HEADER *param;
    res = command->parameter(&param, args, param_idx);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    if (param != NULL) {
        res = candidates_for_token(&sugg, &tokens[tokens.len() - 1], param, param);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
    }
    sugg.move_to(sugg_out);
out:

    return res;
}
static krnl::RESULT try_autocomplete(char **str_out) {

    krnl::RESULT res;
    tb::VECTOR<TOKEN> tokens;
    ARG_LIST args;
    char *str = NULL;
    long param_idx = 0;
    COMMAND const *command = NULL;
    res = command_tokens(&tokens);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    {
        SUGGESTION cmd_sugg;
        cmd_sugg.value = NULL;
        COMMAND_NAME_COMPLETION complt = command_name_completion();
        res = try_autocomplete_for_token(&cmd_sugg, &tokens[0], &complt.completable_header, &complt);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        for (size_t i = 0; i < sizeof(s_commands) / sizeof(*s_commands); i++) {
            if (tb::string::strcmp(s_commands[i]->name, cmd_sugg.value) == 0) {
                command = s_commands[i];
                break;
            }
        }
        tb_assert(command != NULL);
        delete[] cmd_sugg.value;
    }
    while (param_idx + 1 < tokens.len()) {
        COMPLETABLE_HEADER *param;
        res = command->parameter(&param, args, param_idx);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        if (param == NULL) {
            break;
        }
        SUGGESTION arg_sugg = {0, NULL};
        res = try_autocomplete_for_token(&arg_sugg, &tokens[param_idx + 1], param, param);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        res = args.append_owned(arg_sugg.value);
        arg_sugg.value = NULL;
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        param_idx++;
    }

    res = push_str(&str, command->name);
    if (res != krnl::RESULT_OK) {
        delete[] str;
        goto out;
    }

    for (long i = 0; i < args.len(); i++) {
        res = push_char(&str, ' ');
        if (res != krnl::RESULT_OK) {
            delete[] str;
            goto out;
        }
        res = push_str(&str, args[i]);
        if (res != krnl::RESULT_OK) {
            delete[] str;
            goto out;
        }
    }
    *str_out = str;
out:

    return res;
}
static krnl::RESULT execute(void) {

    krnl::RESULT res;
    tb::VECTOR<TOKEN> tokens;
    ARG_LIST args;
    long param_idx = 0;
    COMMAND const *command = NULL;
    res = command_tokens(&tokens);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    {
        SUGGESTION cmd_sugg;
        cmd_sugg.value = NULL;
        COMMAND_NAME_COMPLETION complt = command_name_completion();
        res = try_autocomplete_for_token(&cmd_sugg, &tokens[0], &complt.completable_header, &complt);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        for (size_t i = 0; i < sizeof(s_commands) / sizeof(*s_commands); i++) {
            if (tb::string::strcmp(s_commands[i]->name, cmd_sugg.value) == 0) {
                command = s_commands[i];
                break;
            }
        }
        tb_assert(command != NULL);
        delete[] cmd_sugg.value;
    }
    while (param_idx + 1 < tokens.len()) {
        TOKEN const *token = &tokens[param_idx + 1];
        char *arg = new (NOTHROW) char[token->len + 1];
        if (arg == NULL) {
            res = krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
            goto out;
        }
        tb::memory::copy(arg, token->str, token->len);
        arg[token->len] = 0;
        res = args.append_owned(arg);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        param_idx++;
    }
    command->execute(args);
out:

    return res;
}
static krnl::RESULT prompt(void) {
    krnl::RESULT res;
    tb_printf("C:\\> %s", s_command_buf);
    u::term::flush();
    u::kbd::KEY_EVENT event;
    while (1) {
        u::term::flush();
        u::ps2::check_and_handle_irqs();
        if (!u::kbd::pull_event(&event)) {
            continue;
        }
        if (event.chr != '\0' && event.is_down) {
            char c = event.chr;
            switch (c) {
            case '\r':
            case '\n':
                tb_printf("\n");
                if (!is_empty_trimmed(s_command_buf)) {
                    char *completed_str = NULL;
                    res = try_autocomplete(&completed_str);
                    if (res != krnl::RESULT_OK) {
                        reset_command_buf();
                        return res;
                    }
                    delete[] s_command_buf;
                    s_command_buf = completed_str;
                    res = execute();
                    reset_command_buf();
                    return res;
                }
                return krnl::RESULT_OK;
            case '\t': {
                tb::VECTOR<SUGGESTION> sugg;
                res = candidates(&sugg);
                if (res != krnl::RESULT_OK) {
                    return res;
                }
                if (sugg.len() == 1) {
                    tb::VECTOR<TOKEN> tokens;
                    res = command_tokens(&tokens);
                    if (res != krnl::RESULT_OK) {
                        goto tab_compl_done;
                    }
                    /* NOTE: Last token would end at the end of string, so no need for TOKEN::len */
                    char const *last_comp = tokens[tokens.len() - 1].str;
                    size_t last_comp_len = tb::string::strlen(last_comp);
                    char const *remaining = &sugg[0].value[last_comp_len];
                    res = push_command_buf_str(remaining);
                    if (res != krnl::RESULT_OK) {
                        goto tab_compl_done;
                    }
                    tb_printf("%s", remaining);
                } else if (0 < sugg.len()) {
                    tb_printf("\n");
                    size_t max_len = 0;
                    for (long i = 0; i < sugg.len(); i++) {
                        size_t l = tb::string::strlen(sugg[i].value);
                        if (max_len < l) {
                            max_len = l;
                        }
                    }
                    for (long i = 0; i < sugg.len(); i++) {
                        tb_printf(" %-*s - %s\n", (int)max_len, sugg[i].value, sugg[i].help);
                    }
                }
                res = krnl::RESULT_OK;
            tab_compl_done:
                for (long i = 0; i < sugg.len(); i++) {
                    delete[] sugg[i].value;
                }
                if (res != krnl::RESULT_OK) {
                    return res;
                }
                if (sugg.len() == 1) {
                    break;
                } else {
                    return krnl::RESULT_OK;
                }
            }
            case '\x7f':
            case '\b':
                if (s_command_buf[0] != 0) {
                    pop_command_buf_char();
                    tb_printf("\x08 \x08");
                }
                break;
            default:
                res = push_command_buf_char(c);
                if (res != krnl::RESULT_OK) {
                    return res;
                }
                tb_printf("%c", c);
                break;
            }
        }
    }
    return krnl::RESULT_OK;
}
void u::command::run(void) {
    reset_command_buf();
    while (1) {
        krnl::RESULT res = prompt();
        if (res != krnl::RESULT_OK) {
            tb_printf("Error %lX\n", (long)res);
        }
    }
}

/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "cmds.hh"
#include <kernel/core.hh>
#include <kernel/diagsh.hh>
#include <kernel/hal.hh>
#include <kernel/result.hh>
#include <new.hh>
#include <stddef.h>
#include <toolbox/assert.hh>
#include <toolbox/base.hh>
#include <toolbox/memory.hh>
#include <toolbox/string.hh>
#include <vector.hh>

static CMD const *s_cmds[] = {
    &dsh_reboot,
    &dsh_show,
};

/******************************************************************************/

struct KEYWORD_PARAM {
    COMPLETION_PROVIDER completion_provider;
    KEYWORD const *keywords;
    long keywords_len;
};

static void keyword_param_choices(tb::VECTOR<SUGGESTION> *suggestions_out, void *completion_ctx) {
    KEYWORD_PARAM *self = static_cast<KEYWORD_PARAM *>(completion_ctx);
    SUGGESTION *suggestions = new (NOTHROW) SUGGESTION[self->keywords_len];
    long suggestion_len = self->keywords_len;
    if (suggestions == NULL) {
        suggestion_len = 0;
    } else {
        for (long i = 0; i < self->keywords_len; i++) {
            suggestions[i].value = tb::string::strdup(self->keywords[i].name);
            suggestions[i].help = self->keywords[i].help;
        }
    }
    tb::VECTOR<SUGGESTION> res(suggestions, suggestion_len);
    res.move_to(suggestions_out);
}
krnl::RESULT make_keyword_param(COMPLETION_PROVIDER **completion_provider_out, KEYWORD const *keywords, long keywords_len) {
    KEYWORD_PARAM *param = new (NOTHROW) KEYWORD_PARAM;
    if (param == NULL) {
        return krnl::RESULT_ERR_NOT_ENOUGH_MEM;
    }
    param->completion_provider.choices = keyword_param_choices;
    param->keywords = keywords;
    param->keywords_len = keywords_len;
    *completion_provider_out = &param->completion_provider;
    return krnl::RESULT_OK;
}

/******************************************************************************/

struct CMD_NAME_COMPLETION {
    COMPLETION_PROVIDER completion_provider;
    CMD const **cmds;
    long cmds_len;
};

static void cmd_name_completion_choices(tb::VECTOR<SUGGESTION> *suggestions_out, void *completion_ctx) {
    CMD_NAME_COMPLETION *self = static_cast<CMD_NAME_COMPLETION *>(completion_ctx);
    SUGGESTION *suggestions = new (NOTHROW) SUGGESTION[self->cmds_len];
    long suggestion_len = self->cmds_len;
    if (suggestions == NULL) {
        suggestion_len = 0;
    } else {
        for (long i = 0; i < self->cmds_len; i++) {
            suggestions[i].value = tb::string::strdup(self->cmds[i]->name);
            suggestions[i].help = self->cmds[i]->help;
        }
    }
    tb::VECTOR<SUGGESTION> res(suggestions, suggestion_len);
    res.move_to(suggestions_out);
}
static CMD_NAME_COMPLETION make_cmd_name_completion(CMD const **cmds, long cmds_len) {
    CMD_NAME_COMPLETION cmd_name_ctx;
    cmd_name_ctx.cmds = cmds,
    cmd_name_ctx.cmds_len = cmds_len,
    cmd_name_ctx.completion_provider.choices = cmd_name_completion_choices;
    return cmd_name_ctx;
}

/******************************************************************************/

struct TOKEN {
    char const *text_start;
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
char *ARG_LIST::operator[](long idx) const {
    return this->values[idx];
}
long ARG_LIST::len() const {
    return this->values.len();
}

static krnl::RESULT candidates_for_token(tb::VECTOR<SUGGESTION> *suggestions_out, TOKEN const *input, COMPLETION_PROVIDER *completion_provider, void *completion_ctx) {
    krnl::RESULT res;

    tb::VECTOR<SUGGESTION> suggestions;
    completion_provider->choices(&suggestions, completion_ctx);
    tb::VECTOR<SUGGESTION> matching_suggestions;
    for (long i = 0; i < suggestions.len(); i++) {
        if (tb::string::strncmp(suggestions[i].value, input->text_start, input->len) == 0) {
            res = matching_suggestions.push(&suggestions[i]);
            if (res != krnl::RESULT_OK) {
                goto out;
            }
            suggestions[i].value = NULL;
        }
    }
    res = krnl::RESULT_OK;
out:
    matching_suggestions.move_to(suggestions_out);
    return res;
}
static krnl::RESULT try_autocomplete_for_token(SUGGESTION *suggestions_out, TOKEN const *input, COMPLETION_PROVIDER *completion_provider, void *completion_ctx) {
    tb::VECTOR<SUGGESTION> suggestions;
    krnl::RESULT res = candidates_for_token(&suggestions, input, completion_provider, completion_ctx);
    if (res != krnl::RESULT_OK) {
        goto out;
    } else if (suggestions.len() == 0) {
        res = krnl::RESULT_ERR_SH_INVALID_NAME_OR_ARGS;
        goto out;
    } else if (suggestions.len() != 1) {
        res = krnl::RESULT_ERR_SH_AMBIGUOUS_CMD;
        goto out;
    }
    *suggestions_out = suggestions[0];
    suggestions[0].value = NULL;
    res = krnl::RESULT_OK;
out:
    for (long i = 0; i < suggestions.len(); i++) {
        delete[] suggestions[i].value;
    }
    return res;
}

static krnl::RESULT append_str(char **str_in_out, char const *suffix) {
    char *old_str = *str_in_out;
    size_t old_strlen = 0;
    if (old_str != NULL) {
        old_strlen = tb::string::strlen(old_str);
    }
    size_t suffix_len = tb::string::strlen(suffix);
    char *new_str = new (NOTHROW) char[old_strlen + suffix_len + 1];
    if (new_str == NULL) {
        return krnl::RESULT_ERR_NOT_ENOUGH_MEM;
    }
    if (old_str != NULL) {
        tb::memory::copy(new_str, old_str, old_strlen);
        delete[] old_str;
    }
    tb::memory::copy(&new_str[old_strlen], suffix, suffix_len);
    size_t new_len = old_strlen + suffix_len;
    new_str[new_len] = 0;
    *str_in_out = new_str;
    return krnl::RESULT_OK;
}
static krnl::RESULT append_char(char **str_in_out, char ch) {
    char *old_str = *str_in_out;
    size_t old_strlen = tb::string::strlen(old_str);
    char *new_str = new (NOTHROW) char[old_strlen + 2];
    if (new_str == NULL) {
        return krnl::RESULT_ERR_NOT_ENOUGH_MEM;
    }
    for (size_t i = 0; i <= old_strlen; i++) {
        new_str[i] = old_str[i];
    }
    delete[] old_str;
    new_str[old_strlen] = ch;
    new_str[old_strlen + 1] = 0;
    *str_in_out = new_str;
    return krnl::RESULT_OK;
}
static bool contains_only_spaces(const char *str) {
    while (*str != '\0') {
        if (*str != ' ') {
            return false;
        }
        str++;
    }
    return true;
}

/******************************************************************************/

static char *s_cmd_buf;

static inline CMD_NAME_COMPLETION cmd_name_completion() {
    return make_cmd_name_completion(s_cmds, sizeof(s_cmds) / sizeof(*s_cmds));
}

static krnl::RESULT push_cmd_buf_char(char c) {
    enter_critical_section();
    krnl::RESULT res = append_char(&s_cmd_buf, c);
    leave_critical_section();
    return res;
}
static krnl::RESULT push_cmd_buf_str(char const *str) {
    enter_critical_section();
    krnl::RESULT res = append_str(&s_cmd_buf, str);
    leave_critical_section();
    return res;
}
static void pop_cmd_buf_char(void) {
    enter_critical_section();
    size_t old_strlen = tb::string::strlen(s_cmd_buf);
    s_cmd_buf[old_strlen - 1] = 0;
    leave_critical_section();
}
static void reset_cmd_buf(void) {
    delete[] s_cmd_buf;
    s_cmd_buf = new (NOTHROW) char[1];
    tb_assert(s_cmd_buf != NULL);
}
static krnl::RESULT cmd_tokens(tb::VECTOR<TOKEN> *tokens_out) {
    enter_critical_section();
    krnl::RESULT res;
    tb::VECTOR<TOKEN> res_tokens;
    char const *next = s_cmd_buf;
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
        token.text_start = token_str;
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
    leave_critical_section();
    return res;
}
static krnl::RESULT collect_completion_suggestions(tb::VECTOR<SUGGESTION> *suggestions_out) {
    enter_critical_section();
    krnl::RESULT res;
    ARG_LIST args;
    long param_idx = 0;
    CMD const *cmd = NULL;
    tb::VECTOR<TOKEN> tokens;
    tb::VECTOR<SUGGESTION> suggestions;
    res = cmd_tokens(&tokens);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    if (tokens.len() < 2) {
        /* Return command suggestions */
        CMD_NAME_COMPLETION cmd_name_ctx = cmd_name_completion();
        res = candidates_for_token(suggestions_out, &tokens[0], &cmd_name_ctx.completion_provider, &cmd_name_ctx);
        goto out;
    }
    {
        SUGGESTION cmd_suggestion;
        cmd_suggestion.value = NULL;
        CMD_NAME_COMPLETION cmd_name_ctx = cmd_name_completion();
        res = try_autocomplete_for_token(&cmd_suggestion, &tokens[0], &cmd_name_ctx.completion_provider, &cmd_name_ctx);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        for (size_t i = 0; i < sizeof(s_cmds) / sizeof(*s_cmds); i++) {
            if (tb::string::strcmp(s_cmds[i]->name, cmd_suggestion.value) == 0) {
                cmd = s_cmds[i];
                break;
            }
        }
        tb_assert(cmd != NULL);
        delete[] cmd_suggestion.value;
    }
    /* Autocomplete command except the last component */
    param_idx = 0;
    while (param_idx + 1 < tokens.len() - 1) {
        COMPLETION_PROVIDER *completion_provider;
        res = cmd->param(&completion_provider, args, param_idx);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        if (completion_provider == NULL) {
            break;
        }
        SUGGESTION arg_suggestion = {0, NULL};
        res = try_autocomplete_for_token(&arg_suggestion, &tokens[param_idx + 1], completion_provider, completion_provider);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        res = args.append_owned(arg_suggestion.value);
        arg_suggestion.value = NULL;
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        param_idx++;
    }
    COMPLETION_PROVIDER *completion_provider;
    res = cmd->param(&completion_provider, args, param_idx);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    if (completion_provider != NULL) {
        res = candidates_for_token(&suggestions, &tokens[tokens.len() - 1], completion_provider, completion_provider);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
    }
    suggestions.move_to(suggestions_out);
out:
    leave_critical_section();
    return res;
}
static krnl::RESULT try_autocomplete(char **str_out) {
    enter_critical_section();
    krnl::RESULT res;
    tb::VECTOR<TOKEN> tokens;
    ARG_LIST args;
    char *str = NULL;
    long param_idx = 0;
    CMD const *cmd = NULL;
    res = cmd_tokens(&tokens);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    {
        SUGGESTION cmd_suggestion;
        cmd_suggestion.value = NULL;
        CMD_NAME_COMPLETION completion_provider = cmd_name_completion();
        res = try_autocomplete_for_token(&cmd_suggestion, &tokens[0], &completion_provider.completion_provider, &completion_provider);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        for (size_t i = 0; i < sizeof(s_cmds) / sizeof(*s_cmds); i++) {
            if (tb::string::strcmp(s_cmds[i]->name, cmd_suggestion.value) == 0) {
                cmd = s_cmds[i];
                break;
            }
        }
        tb_assert(cmd != NULL);
        delete[] cmd_suggestion.value;
    }
    while (param_idx + 1 < tokens.len()) {
        COMPLETION_PROVIDER *completion_provider;
        res = cmd->param(&completion_provider, args, param_idx);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        if (completion_provider == NULL) {
            break;
        }
        SUGGESTION arg_suggestion = {0, NULL};
        res = try_autocomplete_for_token(&arg_suggestion, &tokens[param_idx + 1], completion_provider, completion_provider);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        res = args.append_owned(arg_suggestion.value);
        arg_suggestion.value = NULL;
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        param_idx++;
    }

    res = append_str(&str, cmd->name);
    if (res != krnl::RESULT_OK) {
        delete[] str;
        goto out;
    }

    for (long i = 0; i < args.len(); i++) {
        res = append_char(&str, ' ');
        if (res != krnl::RESULT_OK) {
            delete[] str;
            goto out;
        }
        res = append_str(&str, args[i]);
        if (res != krnl::RESULT_OK) {
            delete[] str;
            goto out;
        }
    }
    *str_out = str;
out:
    leave_critical_section();
    return res;
}
static krnl::RESULT execute(void) {
    enter_critical_section();
    krnl::RESULT res;
    tb::VECTOR<TOKEN> tokens;
    ARG_LIST args;
    long param_idx = 0;
    CMD const *cmd = NULL;
    res = cmd_tokens(&tokens);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    {
        SUGGESTION cmd_suggestion;
        cmd_suggestion.value = NULL;
        CMD_NAME_COMPLETION completion_provider = cmd_name_completion();
        res = try_autocomplete_for_token(&cmd_suggestion, &tokens[0], &completion_provider.completion_provider, &completion_provider);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        for (size_t i = 0; i < sizeof(s_cmds) / sizeof(*s_cmds); i++) {
            if (tb::string::strcmp(s_cmds[i]->name, cmd_suggestion.value) == 0) {
                cmd = s_cmds[i];
                break;
            }
        }
        tb_assert(cmd != NULL);
        delete[] cmd_suggestion.value;
    }
    while (param_idx + 1 < tokens.len()) {
        TOKEN const *token = &tokens[param_idx + 1];
        char *arg = new (NOTHROW) char[token->len + 1];
        if (arg == NULL) {
            res = krnl::RESULT_ERR_NOT_ENOUGH_MEM;
            goto out;
        }
        tb::memory::copy(arg, token->text_start, token->len);
        arg[token->len] = 0;
        res = args.append_owned(arg);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        param_idx++;
    }
    cmd->execute(args);
out:
    leave_critical_section();
    return res;
}
static krnl::RESULT prompt(void) {
    krnl::RESULT res;
    tb_printf("diag> %s", s_cmd_buf);
    while (1) {
        int c = krnl::hal::console_read();
        switch (c) {
        case '\r':
            tb_printf("\n");
            if (!contains_only_spaces(s_cmd_buf)) {
                char *completed_str = NULL;
                res = try_autocomplete(&completed_str);
                if (res != krnl::RESULT_OK) {
                    reset_cmd_buf();
                    return res;
                }
                delete[] s_cmd_buf;
                s_cmd_buf = completed_str;
                res = execute();
                reset_cmd_buf();
                return res;
            }
            return krnl::RESULT_OK;
        case '\t': {
            tb::VECTOR<SUGGESTION> suggestions;
            res = collect_completion_suggestions(&suggestions);
            if (res != krnl::RESULT_OK) {
                return res;
            }
            if (suggestions.len() == 1) {
                tb::VECTOR<TOKEN> tokens;
                res = cmd_tokens(&tokens);
                if (res != krnl::RESULT_OK) {
                    goto tab_compl_done;
                }
                /* NOTE: Last token would end at the end of string, so no need for TOKEN::len */
                char const *last_comp = tokens[tokens.len() - 1].text_start;
                size_t last_comp_len = tb::string::strlen(last_comp);
                char const *remaining = &suggestions[0].value[last_comp_len];
                push_cmd_buf_str(remaining);
                tb_printf("%s", remaining);
            } else if (0 < suggestions.len()) {
                tb_printf("\n");
                size_t max_len = 0;
                for (long i = 0; i < suggestions.len(); i++) {
                    size_t l = tb::string::strlen(suggestions[i].value);
                    if (max_len < l) {
                        max_len = l;
                    }
                }
                for (long i = 0; i < suggestions.len(); i++) {
                    tb_printf(" %-*s - %s\n", (int)max_len, suggestions[i].value, suggestions[i].help);
                }
            }
            res = krnl::RESULT_OK;
        tab_compl_done:
            for (long i = 0; i < suggestions.len(); i++) {
                delete[] suggestions[i].value;
            }
            if (res != krnl::RESULT_OK) {
                return res;
            }
            if (suggestions.len() == 1) {
                break;
            } else {
                return krnl::RESULT_OK;
            }
        }
        case '\x7f':
            if (s_cmd_buf[0] != 0) {
                pop_cmd_buf_char();
                tb_printf("\x08 \x08");
            }
            break;
        default:
            tb_printf("%c", c);
            push_cmd_buf_char(c);
            break;
        }
    }
    return krnl::RESULT_OK;
}
void krnl::dsh::run(void) {
    reset_cmd_buf();
    while (1) {
        krnl::RESULT res = prompt();
        if (res != krnl::RESULT_OK) {
            tb_printf("KNL-%lX: %s\n", (long)res, krnl::strerror(res));
        }
    }
}

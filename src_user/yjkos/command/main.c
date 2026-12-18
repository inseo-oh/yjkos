// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include "../kbd.h"
#include "../ps2.h"
#include "cmds.h"
#include "command.h"
#include <kernel/result.h>
#include <toolbox/heap.h>
#include <toolbox/heap.h>
#include <stddef.h>
#include <toolbox/assert.h>
#include <toolbox/base.h>
#include <string.h>
#include <user/term.h>
#include <vector.h>

static CMD const *s_cmds[] = {
    &cmd_reboot,
    &cmd_dir,
    &cmd_cd,
};

char *command_s_cwd;

//==========================================================================*===

typedef struct KEYWORD_PARAM {
    COMPLETION_PROVIDER completion_provider;
    KEYWORD const *keywords;
    long keywords_len;
} KEYWORD_PARAM;

static void keyword_param_choices(SUGGESTION_VECTOR *suggestions_out, void *completion_ctx) {
    KEYWORD_PARAM *self = (KEYWORD_PARAM *)(completion_ctx);
    SUGGESTION *suggestions = heap_malloc(sizeof(SUGGESTION) * (size_t)(self->keywords_len));
    long suggestion_len = self->keywords_len;
    if (suggestions == NULL) {
        suggestion_len = 0;
    } else {
        for (long i = 0; i < self->keywords_len; i++) {
            suggestions[i].value = strdup(self->keywords[i].name);
            suggestions[i].help = self->keywords[i].help;
        }
    }
    SUGGESTION_VECTOR res = {.data = (suggestions), .len = (suggestion_len), .capacity = (suggestion_len)};
    vector_move_to(&(res), suggestions_out);
}
RESULT make_keyword_param(COMPLETION_PROVIDER **completion_provider_out, KEYWORD const *keywords, long keywords_len) {
    KEYWORD_PARAM *param = heap_malloc(sizeof(KEYWORD_PARAM));
    if (param == NULL) {
        return RESULT_ERR_NOT_ENOUGH_MEM;
    }
    param->completion_provider.choices = keyword_param_choices;
    param->keywords = keywords;
    param->keywords_len = keywords_len;
    *completion_provider_out = &param->completion_provider;
    return RESULT_OK;
}

//==========================================================================*===

typedef struct CMD_NAME_COMPLETION {
    COMPLETION_PROVIDER completion_provider;
    CMD const **cmds;
    long cmds_len;
} CMD_NAME_COMPLETION;

static void cmd_name_completion_choices(SUGGESTION_VECTOR *suggestions_out, void *completion_ctx) {
    CMD_NAME_COMPLETION *self = (CMD_NAME_COMPLETION *)(completion_ctx);
    SUGGESTION *suggestions = heap_malloc(sizeof(SUGGESTION) * (size_t)(self->cmds_len));
    long suggestion_len = self->cmds_len;
    if (suggestions == NULL) {
        suggestion_len = 0;
    } else {
        for (long i = 0; i < self->cmds_len; i++) {
            suggestions[i].value = strdup(self->cmds[i]->name);
            suggestions[i].help = self->cmds[i]->help;
        }
    }
    SUGGESTION_VECTOR res = {.data = (suggestions), .len = (suggestion_len), .capacity = (suggestion_len)};
    vector_move_to(&(res), suggestions_out);
}
static CMD_NAME_COMPLETION make_cmd_name_completion(CMD const **cmds, long cmds_len) {
    CMD_NAME_COMPLETION cmd_name_ctx;
    cmd_name_ctx.cmds = cmds,
    cmd_name_ctx.cmds_len = cmds_len,
    cmd_name_ctx.completion_provider.choices = cmd_name_completion_choices;
    return cmd_name_ctx;
}

//==========================================================================*===

typedef struct TOKEN {
    char const *text_start;
    long len;
} TOKEN;
typedef VECTOR(TOKEN) TOKEN_VECTOR;

void arg_list_init(ARG_LIST *self) { self->values.data = NULL; self->values.len = 0; self->values.capacity = 0; }
void arg_list_destroy(ARG_LIST *self) {
    for (long i = 0; i < self->values.len; i++) heap_free(self->values.data[i]);
    vector_clear(&self->values);
}
RESULT arg_list_append_owned(ARG_LIST *self, char *value) {
    assert(value != NULL);
    RESULT res = vector_push(&self->values, &value);
    if (res != RESULT_OK) heap_free(value);
    return res;
}
char *arg_list_get(ARG_LIST const *self, long idx) { return self->values.data[idx]; }
long arg_list_len(ARG_LIST const *self) { return self->values.len; }

static RESULT candidates_for_token(SUGGESTION_VECTOR *suggestions_out, TOKEN const *input, COMPLETION_PROVIDER *completion_provider, void *completion_ctx) {
    RESULT res;

    SUGGESTION_VECTOR suggestions = {0};
    completion_provider->choices(&suggestions, completion_ctx);
    SUGGESTION_VECTOR matching_suggestions = {0};
    for (long i = 0; i < suggestions.len; i++) {
        if (strncmp(suggestions.data[i].value, input->text_start, input->len) == 0) {
            res = vector_push(&(matching_suggestions), &suggestions.data[i]);
            if (res != RESULT_OK) {
                goto out;
            }
            suggestions.data[i].value = NULL;
        }
    }
    res = RESULT_OK;
out:
    vector_move_to(&(matching_suggestions), suggestions_out);
    return res;
}
static RESULT try_autocomplete_for_token(SUGGESTION *suggestions_out, TOKEN const *input, COMPLETION_PROVIDER *completion_provider, void *completion_ctx) {
    SUGGESTION_VECTOR suggestions = {0};
    RESULT res = candidates_for_token(&suggestions, input, completion_provider, completion_ctx);
    if (res != RESULT_OK) {
        goto out;
    } else if (suggestions.len == 0) {
        res = RESULT_ERR_SH_INVALID_NAME_OR_ARGS;
        goto out;
    } else if (suggestions.len != 1) {
        res = RESULT_ERR_SH_AMBIGUOUS_CMD;
        goto out;
    }
    *suggestions_out = suggestions.data[0];
    suggestions.data[0].value = NULL;
    res = RESULT_OK;
out:
    for (long i = 0; i < suggestions.len; i++) {
        heap_free(suggestions.data[i].value);
    }
    return res;
}

static RESULT append_str(char **str_in_out, char const *suffix) {
    char *old_str = *str_in_out;
    size_t old_strlen = 0;
    if (old_str != NULL) {
        old_strlen = strlen(old_str);
    }
    size_t suffix_len = strlen(suffix);
    char *new_str = heap_malloc(sizeof(char) * (size_t)(old_strlen + suffix_len + 1));
    if (new_str == NULL) {
        return RESULT_ERR_NOT_ENOUGH_MEM;
    }
    if (old_str != NULL) {
        memcpy(new_str, old_str, old_strlen);
        heap_free(old_str);
    }
    memcpy(&new_str[old_strlen], suffix, suffix_len);
    size_t new_len = old_strlen + suffix_len;
    new_str[new_len] = 0;
    *str_in_out = new_str;
    return RESULT_OK;
}
static RESULT append_char(char **str_in_out, char ch) {
    char *old_str = *str_in_out;
    size_t old_strlen = strlen(old_str);
    char *new_str = heap_malloc(sizeof(char) * (size_t)(old_strlen + 2));
    if (new_str == NULL) {
        return RESULT_ERR_NOT_ENOUGH_MEM;
    }
    for (size_t i = 0; i <= old_strlen; i++) {
        new_str[i] = old_str[i];
    }
    heap_free(old_str);
    new_str[old_strlen] = ch;
    new_str[old_strlen + 1] = 0;
    *str_in_out = new_str;
    return RESULT_OK;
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

//==========================================================================*===

static char *s_cmd_buf;

static inline CMD_NAME_COMPLETION cmd_name_completion() {
    return make_cmd_name_completion(s_cmds, sizeof(s_cmds) / sizeof(*s_cmds));
}
static RESULT push_cmd_buf_char(char c) {
    RESULT res = append_char(&s_cmd_buf, c);
    return res;
}
static RESULT push_cmd_buf_str(char const *str) {
    RESULT res = append_str(&s_cmd_buf, str);
    return res;
}
static void pop_cmd_buf_char(void) {
    size_t old_strlen = strlen(s_cmd_buf);
    s_cmd_buf[old_strlen - 1] = 0;
}
static void reset_cmd_buf(void) {
    heap_free(s_cmd_buf);
    s_cmd_buf = heap_malloc(sizeof(char) * (size_t)(1));
    assert(s_cmd_buf != NULL);
}
static RESULT cmd_tokens(TOKEN_VECTOR *tokens_out) {
    RESULT res;
    TOKEN_VECTOR res_tokens = {0};
    char const *next = s_cmd_buf;
    while (next != NULL) {
        while (*next == ' ') {
            next++;
        }
        char const *token_str = next;
        long token_len;
        char *next_del;
        if (res_tokens.len == 0) {
            next_del = (char *)(next);
            while (*next_del != ' ' && *next_del != '/' && *next_del != '.' && *next_del != 0) {
                next_del++;
                continue;
            }
            if (*next_del == 0) {
                next_del = NULL;
            }
        } else {
            next_del = strchr(next, ' ');
        }
        if (next_del == NULL) {
            token_len = strlen(next);
        } else {
            token_len = next_del - next;
        }
        TOKEN token;
        token.text_start = token_str;
        token.len = token_len;
        res = vector_push(&(res_tokens), &token);
        if (res != RESULT_OK) {
            goto out;
        }
        next = next_del;
    }
    vector_move_to(&(res_tokens), tokens_out);
    res = RESULT_OK;
out:

    return res;
}
static RESULT collect_completion_suggestions(SUGGESTION_VECTOR *suggestions_out) {
    RESULT res;
    ARG_LIST args = {0};
    long param_idx = 0;
    CMD const *cmd = NULL;
    TOKEN_VECTOR tokens = {0};
    SUGGESTION_VECTOR suggestions = {0};
    res = cmd_tokens(&tokens);
    if (res != RESULT_OK) {
        goto out;
    }
    if (tokens.len < 2) {
        // Return command suggestions
        CMD_NAME_COMPLETION cmd_name_ctx = cmd_name_completion();
        res = candidates_for_token(suggestions_out, &tokens.data[0], &cmd_name_ctx.completion_provider, &cmd_name_ctx);
        goto out;
    }
    {
        SUGGESTION cmd_suggestion;
        cmd_suggestion.value = NULL;
        CMD_NAME_COMPLETION cmd_name_ctx = cmd_name_completion();
        res = try_autocomplete_for_token(&cmd_suggestion, &tokens.data[0], &cmd_name_ctx.completion_provider, &cmd_name_ctx);
        if (res != RESULT_OK) {
            goto out;
        }
        for (size_t i = 0; i < sizeof(s_cmds) / sizeof(*s_cmds); i++) {
            if (strcmp(s_cmds[i]->name, cmd_suggestion.value) == 0) {
                cmd = s_cmds[i];
                break;
            }
        }
        assert(cmd != NULL);
        heap_free(cmd_suggestion.value);
    }
    // Autocomplete command except the last component
    param_idx = 0;
    while (param_idx + 1 < tokens.len - 1) {
        COMPLETION_PROVIDER *completion_provider;
        res = cmd->param(&completion_provider, &args, param_idx);
        if (res != RESULT_OK) {
            goto out;
        }
        if (completion_provider == NULL) {
            break;
        }
        SUGGESTION arg_suggestion = {0, NULL};
        res = try_autocomplete_for_token(&arg_suggestion, &tokens.data[param_idx + 1], completion_provider, completion_provider);
        if (res != RESULT_OK) {
            goto out;
        }
        res = arg_list_append_owned(&args, arg_suggestion.value);
        arg_suggestion.value = NULL;
        if (res != RESULT_OK) {
            goto out;
        }
        param_idx++;
    }
    COMPLETION_PROVIDER *completion_provider;
    res = cmd->param(&completion_provider, &args, param_idx);
    if (res != RESULT_OK) {
        goto out;
    }
    if (completion_provider != NULL) {
        res = candidates_for_token(&suggestions, &tokens.data[tokens.len - 1], completion_provider, completion_provider);
        if (res != RESULT_OK) {
            goto out;
        }
    }
    vector_move_to(&(suggestions), suggestions_out);
out:

    return res;
}
static RESULT execute(void) {
    RESULT res;
    TOKEN_VECTOR tokens = {0};
    ARG_LIST args = {0};
    long param_idx = 0;
    CMD const *cmd = NULL;
    res = cmd_tokens(&tokens);
    if (res != RESULT_OK) {
        goto out;
    }
    for (size_t i = 0; i < sizeof(s_cmds) / sizeof(*s_cmds); i++) {
        char const *name = s_cmds[i]->name;
        if (strlen(name) == (size_t)tokens.data[0].len && strncmp(name, tokens.data[0].text_start, tokens.data[0].len) == 0) {
            cmd = s_cmds[i];
            break;
        }
    }
    if (cmd == NULL) {
        res = RESULT_ERR_SH_INVALID_NAME_OR_ARGS;
        goto out;
    }
    while (param_idx + 1 < tokens.len) {
        TOKEN const *token = &tokens.data[param_idx + 1];
        if (token->len == 0) {
            param_idx++;
            continue;
        }
        char *arg = heap_malloc(sizeof(char) * (size_t)(token->len + 1));
        if (arg == NULL) {
            res = RESULT_ERR_NOT_ENOUGH_MEM;
            goto out;
        }
        memcpy(arg, token->text_start, token->len);
        arg[token->len] = 0;
        res = arg_list_append_owned(&args, arg);
        if (res != RESULT_OK) {
            goto out;
        }
        param_idx++;
    }
    cmd->execute(&args);
out:

    return res;
}
static RESULT prompt(void) {
    RESULT res;
    printf("%s> %s", command_s_cwd, s_cmd_buf);
    term_flush();
    KBD_KEY_EVENT event;
    while (1) {
        term_flush();
        ps2_check_and_handle_irqs();
        if (!kbd_pull_event(&event)) {
            continue;
        }
        if (event.ch != '\0' && event.is_down) {
            char c = event.ch;
            switch (c) {
            case '\r':
            case '\n':
                printf("\n");
                if (!contains_only_spaces(s_cmd_buf)) {
                    res = execute();
                    reset_cmd_buf();
                    return res;
                }
                return RESULT_OK;
            case '\t': {
                SUGGESTION_VECTOR suggestions = {0};
                res = collect_completion_suggestions(&suggestions);
                if (res != RESULT_OK) {
                    return res;
                }
                if (suggestions.len == 1) {
                    TOKEN_VECTOR tokens = {0};
                    res = cmd_tokens(&tokens);
                    if (res != RESULT_OK) {
                        goto tab_compl_done;
                    }
                    // NOTE: Last token would end at the end of string, so no need for TOKEN.len
                    char const *last_comp = tokens.data[tokens.len - 1].text_start;
                    size_t last_comp_len = strlen(last_comp);
                    size_t suggestion_len = strlen(suggestions.data[0].value);
                    char const *remaining = "";
                    if (last_comp_len < suggestion_len) {
                        remaining = &suggestions.data[0].value[last_comp_len];
                    }
                    res = push_cmd_buf_str(remaining);
                    if (res != RESULT_OK) {
                        goto tab_compl_done;
                    }
                    printf("%s", remaining);
                } else if (0 < suggestions.len) {
                    printf("\n");
                    size_t max_len = 0;
                    for (long i = 0; i < suggestions.len; i++) {
                        size_t l = strlen(suggestions.data[i].value);
                        if (max_len < l) {
                            max_len = l;
                        }
                    }
                    for (long i = 0; i < suggestions.len; i++) {
                        printf(" %-*s - %s\n", (int)max_len, suggestions.data[i].value, suggestions.data[i].help);
                    }
                }
                res = RESULT_OK;
            tab_compl_done:
                for (long i = 0; i < suggestions.len; i++) {
                    heap_free(suggestions.data[i].value);
                }
                if (res != RESULT_OK) {
                    return res;
                }
                if (suggestions.len == 1) {
                    break;
                } else {
                    printf("\n");
                    return RESULT_OK;
                }
            }
            case '\x7f':
            case '\b':
                if (s_cmd_buf[0] != 0) {
                    pop_cmd_buf_char();
                    printf("\x08 \x08");
                }
                break;
            default:
                res = push_cmd_buf_char(c);
                if (res != RESULT_OK) {
                    return res;
                }
                printf("%c", c);
                break;
            }
        }
    }
    return RESULT_OK;
}
void command_run(void) {
    command_s_cwd = strdup("A:\\");
    assert(command_s_cwd != NULL);
    reset_cmd_buf();
    while (1) {
        RESULT res = prompt();
        if (res != RESULT_OK) {
            printf("Error %lX: %s\n", (long)res, strerror(res));
        }
    }
}

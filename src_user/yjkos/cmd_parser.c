// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include "cmd_parser.h"
#include "command/cmds.h"
#include <kernel/result.h>
#include <toolbox/heap.h>
#include <toolbox/heap.h>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.h>
#include <toolbox/base.h>
#include <toolbox/ctors.h>
#include <string.h>
#include <user/system.h>
#include <user/term.h>
#include <vector.h>

typedef struct VALUE_PARAM {
    PARAM base;
    char *name;
    char *parsed_value;
} VALUE_PARAM;
typedef struct SWITCH_PARAM {
    PARAM base;
    PARAM_LIST parsed_inner_args;
    char parsed_switch_char;
    bool set;
} SWITCH_PARAM;
typedef struct OPTIONAL_PARAM {
    PARAM base;
    PARAM_LIST parsed_inner_args;
    bool set;
} OPTIONAL_PARAM;
typedef struct DELIM_PARAM {
    PARAM base;
    PARAM_LIST parsed_inner_args;
    char delim_char;
    bool set;
} DELIM_PARAM;

static PARAM_TYPE value_param_type(PARAM const *self) { (void)self; return PARAM_TYPE_VALUE; }
static char const *value_param_text(PARAM const *base) { return ((VALUE_PARAM const *)base)->parsed_value; }
static bool value_param_is_set(PARAM const *base) { return ((VALUE_PARAM const *)base)->parsed_value != NULL; }
static char no_switch_char(PARAM const *self) { (void)self; return 0; }
static PARAM_LIST const *no_inner_args(PARAM const *self) { (void)self; return NULL; }
static void value_param_destroy(PARAM *base) { VALUE_PARAM *self=(VALUE_PARAM *)base; heap_free(self->name); heap_free(self->parsed_value); heap_free(self->base.help); heap_free(self); }
static PARAM_TYPE switch_param_type(PARAM const *self) { (void)self; return PARAM_TYPE_SWITCH; }
static bool switch_param_is_set(PARAM const *base) { return ((SWITCH_PARAM const *)base)->set; }
static char switch_param_char(PARAM const *base) { return ((SWITCH_PARAM const *)base)->parsed_switch_char; }
static PARAM_LIST const *switch_param_inner(PARAM const *base) { return &((SWITCH_PARAM const *)base)->parsed_inner_args; }
static void switch_param_destroy(PARAM *base) { SWITCH_PARAM *self=(SWITCH_PARAM *)base; param_list_destroy(&self->parsed_inner_args); heap_free(self->base.help); heap_free(self); }
static PARAM_TYPE optional_param_type(PARAM const *self) { (void)self; return PARAM_TYPE_OPTIONAL; }
static bool optional_param_is_set(PARAM const *base) { return ((OPTIONAL_PARAM const *)base)->set; }
static PARAM_LIST const *optional_param_inner(PARAM const *base) { return &((OPTIONAL_PARAM const *)base)->parsed_inner_args; }
static void optional_param_destroy(PARAM *base) { OPTIONAL_PARAM *self=(OPTIONAL_PARAM *)base; param_list_destroy(&self->parsed_inner_args); heap_free(self->base.help); heap_free(self); }
static PARAM_TYPE delim_param_type(PARAM const *self) { (void)self; return PARAM_TYPE_DELIM; }
static bool delim_param_is_set(PARAM const *base) { return ((DELIM_PARAM const *)base)->set; }
static PARAM_LIST const *delim_param_inner(PARAM const *base) { return &((DELIM_PARAM const *)base)->parsed_inner_args; }
static void delim_param_destroy(PARAM *base) { DELIM_PARAM *self=(DELIM_PARAM *)base; param_list_destroy(&self->parsed_inner_args); heap_free(self->base.help); heap_free(self); }
static PARAM_VTABLE const value_vtable={value_param_type,value_param_text,value_param_is_set,no_switch_char,no_inner_args,value_param_destroy};
static PARAM_VTABLE const switch_vtable={switch_param_type,NULL,switch_param_is_set,switch_param_char,switch_param_inner,switch_param_destroy};
static PARAM_VTABLE const optional_vtable={optional_param_type,NULL,optional_param_is_set,no_switch_char,optional_param_inner,optional_param_destroy};
static PARAM_VTABLE const delim_vtable={delim_param_type,NULL,delim_param_is_set,no_switch_char,delim_param_inner,delim_param_destroy};
void param_destroy(PARAM *self) { if (self != NULL) self->vtable->destroy(self); }
void param_list_destroy(PARAM_LIST *self) { for (long i=0;i<self->len;i++) param_destroy(self->data[i]); vector_clear(self); }
static bool is_delim_char(char ch) {
    switch (ch) {
    case ':':
        return true;
    default:
        return false;
    }
}
static RESULT parse_param(PARAM **param_out, char const **fmt_cursor, char const *fmt_end) {
    RESULT res;
    char const *next_fmt_char = *fmt_cursor;
    if (next_fmt_char >= fmt_end) {
        res = RESULT_ERR_INVALID_ARG;
        goto out;
    }
    if (*next_fmt_char == '[') {
        next_fmt_char++;
        // Optional argument
        char const *optional_end = next_fmt_char;
        long optional_depth = 1;
        while (optional_end < fmt_end && optional_depth > 0) {
            if (*optional_end == '[') {
                optional_depth++;
            } else if (*optional_end == ']') {
                optional_depth--;
                if (optional_depth == 0) {
                    break;
                }
            }
            optional_end++;
        }
        if (optional_depth != 0) {
            res = RESULT_ERR_INVALID_ARG;
            goto out;
        }
        PARAM_LIST args = {0};
        while (next_fmt_char < optional_end) {
            PARAM *inner_arg;
            res = parse_param(&inner_arg, &next_fmt_char, optional_end);
            if (res != RESULT_OK) {
                goto out;
            }
            res = vector_push(&(args), &inner_arg);
            if (res != RESULT_OK) {
                param_destroy(inner_arg);
                goto out;
            }
        }
        if (next_fmt_char != optional_end) {
            res = RESULT_ERR_INVALID_ARG;
            goto out;
        }
        next_fmt_char = optional_end + 1;
        OPTIONAL_PARAM *arg = heap_malloc(sizeof(OPTIONAL_PARAM));
        if (arg == NULL) {
            res = RESULT_ERR_NOT_ENOUGH_MEM;
            goto out;
        }
        arg->base.vtable = &optional_vtable; arg->base.help = NULL; arg->set = false; arg->parsed_inner_args = (PARAM_LIST){0};
        vector_move_to(&(args), &arg->parsed_inner_args);
        *param_out = &arg->base;
    } else if (*next_fmt_char == '/') {
        // Switch argument
        next_fmt_char++;
        if (next_fmt_char >= fmt_end || !('A' <= *next_fmt_char && *next_fmt_char <= 'Z')) {
            res = RESULT_ERR_INVALID_ARG;
            goto out;
        }
        char switch_char = *next_fmt_char;
        next_fmt_char++;
        PARAM_LIST args = {0};
        while (next_fmt_char < fmt_end) {
            PARAM *inner_arg;
            res = parse_param(&inner_arg, &next_fmt_char, fmt_end);
            if (res != RESULT_OK) {
                goto out;
            }
            res = vector_push(&(args), &inner_arg);
            if (res != RESULT_OK) {
                param_destroy(inner_arg);
                goto out;
            }
        }
        SWITCH_PARAM *arg = heap_malloc(sizeof(SWITCH_PARAM));
        if (arg == NULL) {
            res = RESULT_ERR_NOT_ENOUGH_MEM;
            goto out;
        }
        arg->base.vtable = &switch_vtable; arg->base.help = NULL; arg->parsed_switch_char = switch_char; arg->set = false; arg->parsed_inner_args = (PARAM_LIST){0};
        vector_move_to(&(args), &arg->parsed_inner_args);
        *param_out = &arg->base;
    } else if (is_delim_char(*next_fmt_char)) {
        char delim_char = *next_fmt_char;
        next_fmt_char++;
        DELIM_PARAM *arg = heap_malloc(sizeof(DELIM_PARAM));
        if (arg == NULL) {
            res = RESULT_ERR_NOT_ENOUGH_MEM;
            goto out;
        }
        arg->base.vtable = &delim_vtable; arg->base.help = NULL; arg->delim_char = delim_char; arg->set = false; arg->parsed_inner_args = (PARAM_LIST){0};
        *param_out = &arg->base;
    } else {
        // Value argument
        char const *start_pos = next_fmt_char;
        char const *end_pos = NULL;
        while (('a' <= *next_fmt_char && *next_fmt_char <= 'z') ||
               ('A' <= *next_fmt_char && *next_fmt_char <= 'Z') ||
               ('0' <= *next_fmt_char && *next_fmt_char <= '9') ||
               *next_fmt_char == '_') {
            next_fmt_char++;
            end_pos = next_fmt_char;
        }
        if (end_pos == NULL) {
            res = RESULT_ERR_INVALID_ARG;
            goto out;
        }
        long len = end_pos - start_pos;
        char *arg_name = heap_malloc(sizeof(char) * (size_t)(len + 1));
        if (arg_name == NULL) {
            res = RESULT_ERR_NOT_ENOUGH_MEM;
            goto out;
        }
        memcpy(arg_name, start_pos, len);
        arg_name[len] = 0;
        VALUE_PARAM *arg = heap_malloc(sizeof(VALUE_PARAM));
        if (arg == NULL) {
            heap_free(arg_name);
            res = RESULT_ERR_NOT_ENOUGH_MEM;
            goto out;
        }
        arg->base.vtable = &value_vtable; arg->base.help = NULL; arg->name = arg_name; arg->parsed_value = NULL;
        *param_out = &arg->base;
    }
    *fmt_cursor = next_fmt_char;
    res = RESULT_OK;
out:
    // TODO: Clean up arguments on failure
    return res;
}
RESULT parse_fmt(PARAM_LIST *params_out, char const *help_str) {
    RESULT res;
    PARAM_LIST args = {0};
    char const *next_fmt_char = help_str;
    while (*next_fmt_char != 0) {
        // Skip empty lines. Each non-empty line describes one argument.
        while (*next_fmt_char == '\r' || *next_fmt_char == '\n') {
            next_fmt_char++;
        }
        if (*next_fmt_char == 0) {
            break;
        }
        char const *line_start = next_fmt_char;
        char const *line_end = line_start;
        while (*line_end != 0 && *line_end != '\n') {
            line_end++;
        }
        char const *content_end = line_end;
        if (content_end > line_start && content_end[-1] == '\r') {
            content_end--;
        }
        char const *fmt_end = line_start;
        while (fmt_end < content_end && *fmt_end != ' ') {
            fmt_end++;
        }
        char const *help_start = fmt_end < content_end ? fmt_end + 1 : content_end;
        PARAM *arg;
        res = parse_param(&arg, &next_fmt_char, fmt_end);
        if (res != RESULT_OK) {
            goto out;
        }
        if (next_fmt_char != fmt_end) {
            param_destroy((PARAM *)arg);
            res = RESULT_ERR_INVALID_ARG;
            goto out;
        }
        long help_len = content_end - help_start;
        arg->help = heap_malloc(sizeof(char) * (size_t)(help_len + 1));
        if (arg->help == NULL) {
            param_destroy((PARAM *)arg);
            res = RESULT_ERR_NOT_ENOUGH_MEM;
            goto out;
        }
        memcpy(arg->help, help_start, help_len);
        arg->help[help_len] = 0;
        res = vector_push(&(args), &arg);
        if (res != RESULT_OK) {
            param_destroy((PARAM *)arg);
            goto out;
        }
        next_fmt_char = line_end;
        if (*next_fmt_char == '\n') {
            next_fmt_char++;
        }
    }
    vector_move_to(&(args), params_out);
    res = RESULT_OK;
out:
    return res;
}
static RESULT parse_nested_args(char const **inner_arg, PARAM_LIST *params) {
    RESULT res;
    char const *inner_arg_in = *inner_arg;
    // NOTE: Everything is positional in inner args
    for (long i = 0; i < params->len; i++) {
        switch (params->data[i]->vtable->param_type(params->data[i])) {
        case PARAM_TYPE_SWITCH: {
            // doesn't seem useful, but whatever...
            SWITCH_PARAM *switch_param = (SWITCH_PARAM *)(params->data[i]);
            if (inner_arg_in[0] == 0) {
                res = RESULT_ERR_INVALID_ARG;
                goto out;
            }
            if (inner_arg_in[0] != '/' || inner_arg_in[1] != switch_param->parsed_switch_char) {
                res = RESULT_ERR_INVALID_ARG;
                goto out;
            }
            inner_arg_in += 2;
            res = parse_nested_args(&inner_arg_in, &switch_param->parsed_inner_args);
            if (res != RESULT_OK) {
                goto out;
            }
            switch_param->set = true;
            break;
        }
        case PARAM_TYPE_DELIM: {
            DELIM_PARAM *delim_param = (DELIM_PARAM *)(params->data[i]);
            if (inner_arg_in[0] != delim_param->delim_char) {
                res = RESULT_ERR_INVALID_ARG;
                goto out;
            }
            delim_param->set = true;
            inner_arg_in = &inner_arg_in[1];
            break;
        }
        case PARAM_TYPE_OPTIONAL: {
            OPTIONAL_PARAM *optional_param = (OPTIONAL_PARAM *)(params->data[i]);
            char const *optional_arg_in = inner_arg_in;
            res = parse_nested_args(&optional_arg_in, &optional_param->parsed_inner_args);
            if (res == RESULT_OK) {
                inner_arg_in = optional_arg_in;
                optional_param->set = true;
            } else if (res != RESULT_ERR_INVALID_ARG) {
                goto out;
            } else {
                res = RESULT_OK;
            }
            break;
        }
        case PARAM_TYPE_VALUE: {
            VALUE_PARAM *value_param = (VALUE_PARAM *)(params->data[i]);
            char const *start_pos = inner_arg_in;
            char const *end_pos = inner_arg_in;
            while (*end_pos != 0 && !is_delim_char(*end_pos)) {
                end_pos++;
            }
            long len = end_pos - start_pos;
            if (len == 0) {
                res = RESULT_ERR_INVALID_ARG;
                goto out;
            }
            char *arg_value = heap_malloc(sizeof(char) * (size_t)(len + 1));
            if (arg_value == NULL) {
                res = RESULT_ERR_NOT_ENOUGH_MEM;
                goto out;
            }
            memcpy(arg_value, start_pos, len);
            arg_value[len] = 0;
            inner_arg_in = end_pos;
            heap_free(value_param->parsed_value);
            value_param->parsed_value = arg_value;
            break;
        }
        }
    }
    *inner_arg = inner_arg_in;
    res = RESULT_OK;
out:
    return res;
}
RESULT parse_args(ARG_LIST const *raw_args, PARAM_LIST *params) {
    // Handle switch arguments
    for (long i = 0; i < raw_args->values.len; i++) {
        if (raw_args->values.data[i][0] != '/') {
            continue;
        }
        char switch_char = raw_args->values.data[i][1];
        if (switch_char == 0) {
            return RESULT_ERR_INVALID_ARG;
        }
        SWITCH_PARAM *param = NULL;
        for (long i = 0; i < params->len; i++) {
            if (params->data[i]->vtable->param_type(params->data[i]) == PARAM_TYPE_SWITCH) {
                param = (SWITCH_PARAM *)(params->data[i]);
                if (param->parsed_switch_char == switch_char) {
                    break;
                } else {
                    param = NULL;
                }
            }
        }
        if (param == NULL) {
            return RESULT_ERR_INVALID_ARG;
        }
        param->set = true;
        char const *inner_arg_raw = &raw_args->values.data[i][2];
        RESULT res = parse_nested_args(&inner_arg_raw, &param->parsed_inner_args);
        if (res != RESULT_OK) {
            return res;
        }
        if (inner_arg_raw[0] != 0) {
            return RESULT_ERR_INVALID_ARG;
        }
    }
    // Handle positional arguments
    long param_idx = 0;
    for (long i = 0; i < raw_args->values.len; i++) {
        if (raw_args->values.data[i][0] == '/') {
            continue;
        }
        VALUE_PARAM *value_param = NULL;
        OPTIONAL_PARAM *optional_param = NULL;
        for (; param_idx < params->len; param_idx++) {
            switch (params->data[param_idx]->vtable->param_type(params->data[param_idx])) {
            case PARAM_TYPE_VALUE:
                value_param = (VALUE_PARAM *)(params->data[param_idx]);
                break;
            case PARAM_TYPE_OPTIONAL:
                optional_param = (OPTIONAL_PARAM *)(params->data[param_idx]);
                break;
            default:
                continue;
            }
            break;
        }
        if (value_param == NULL && optional_param == NULL) {
            return RESULT_ERR_INVALID_ARG;
        } else if (value_param != NULL) {
            char *value = strdup(raw_args->values.data[i]);
            if (value == NULL) {
                return RESULT_ERR_NOT_ENOUGH_MEM;
            }
            heap_free(value_param->parsed_value);
            value_param->parsed_value = value;
        } else if (optional_param != NULL) {
            char const *inner_arg_raw = raw_args->values.data[i];
            RESULT res = parse_nested_args(&inner_arg_raw, &optional_param->parsed_inner_args);
            if (res == RESULT_ERR_INVALID_ARG) {
                i--;
                param_idx++;
                continue;
            } else if (res != RESULT_OK) {
                return res;
            }
            if (inner_arg_raw[0] != 0) {
                return RESULT_ERR_INVALID_ARG;
            }
            optional_param->set = true;
        }
        param_idx++;
    }
    for (long i = 0; i < params->len; i++) {
        if (params->data[i]->vtable->param_type(params->data[i]) == PARAM_TYPE_VALUE) {
            VALUE_PARAM *param = (VALUE_PARAM *)(params->data[i]);
            if (param->parsed_value == NULL) {
                return RESULT_ERR_INVALID_ARG;
            }
        }
    }
    return RESULT_OK;
}

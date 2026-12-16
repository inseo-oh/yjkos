/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "cmd_parser.hh"
#include "command/cmds.hh"
#include <kernel/result.hh>
#include <new.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.hh>
#include <toolbox/base.hh>
#include <toolbox/ctors.hh>
#include <toolbox/memory.hh>
#include <toolbox/string.hh>
#include <user/system.hh>
#include <user/term.hh>
#include <vector.hh>

u::cmd_parser::PARAM_LIST::~PARAM_LIST() {
    for (long idx = 0; idx < this->len(); idx++) {
        delete (*this)[idx];
    }
}
struct VALUE_PARAM : u::cmd_parser::PARAM {
    VALUE_PARAM(char *name) : name(name), parsed_value(NULL) {}
    ~VALUE_PARAM() {
        delete[] name;
        delete[] parsed_value;
    }
    u::cmd_parser::PARAM_TYPE param_type() const { return u::cmd_parser::PARAM_TYPE_VALUE; }
    char const *text_value() const { return this->parsed_value; }
    bool is_set() const { return this->parsed_value != NULL; }

    char *name;
    char *parsed_value;
};
struct SWITCH_PARAM : u::cmd_parser::PARAM {
    SWITCH_PARAM(char switch_char) : parsed_switch_char(switch_char), set(false) {}
    u::cmd_parser::PARAM_TYPE param_type() const { return u::cmd_parser::PARAM_TYPE_SWITCH; }
    bool is_set() const { return this->set; }
    char switch_char() const { return this->parsed_switch_char; }
    u::cmd_parser::PARAM_LIST const *get_parsed_inner_args() const { return &this->parsed_inner_args; }

    u::cmd_parser::PARAM_LIST parsed_inner_args;
    char parsed_switch_char;
    bool set;
};
struct OPTIONAL_PARAM : u::cmd_parser::PARAM {
    OPTIONAL_PARAM() : set(false) {}
    u::cmd_parser::PARAM_TYPE param_type() const { return u::cmd_parser::PARAM_TYPE_OPTIONAL; }
    bool is_set() const { return this->set; }
    u::cmd_parser::PARAM_LIST const *get_parsed_inner_args() const { return &this->parsed_inner_args; }

    u::cmd_parser::PARAM_LIST parsed_inner_args;
    bool set;
};
struct DELIM_PARAM : u::cmd_parser::PARAM {
    DELIM_PARAM(char delim_char) : delim_char(delim_char), set(false) {}
    u::cmd_parser::PARAM_TYPE param_type() const { return u::cmd_parser::PARAM_TYPE_DELIM; }
    bool is_set() const { return this->set; }
    u::cmd_parser::PARAM_LIST const *get_parsed_inner_args() const { return &this->parsed_inner_args; }

    u::cmd_parser::PARAM_LIST parsed_inner_args;
    char delim_char;
    bool set;
};
static bool is_delim_char(char ch) {
    switch (ch) {
    case ':':
        return true;
    default:
        return false;
    }
}
static krnl::RESULT parse_param(u::cmd_parser::PARAM **param_out, char const **fmt_cursor, char const *fmt_end) {
    krnl::RESULT res;
    char const *next_fmt_char = *fmt_cursor;
    if (next_fmt_char >= fmt_end) {
        res = krnl::RESULT_ERR_INVALID_ARG;
        goto out;
    }
    if (*next_fmt_char == '[') {
        next_fmt_char++;
        /* Optional argument */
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
            res = krnl::RESULT_ERR_INVALID_ARG;
            goto out;
        }
        u::cmd_parser::PARAM_LIST args;
        while (next_fmt_char < optional_end) {
            u::cmd_parser::PARAM *inner_arg;
            res = parse_param(&inner_arg, &next_fmt_char, optional_end);
            if (res != krnl::RESULT_OK) {
                goto out;
            }
            res = args.push(&inner_arg);
            if (res != krnl::RESULT_OK) {
                delete inner_arg;
                goto out;
            }
        }
        if (next_fmt_char != optional_end) {
            res = krnl::RESULT_ERR_INVALID_ARG;
            goto out;
        }
        next_fmt_char = optional_end + 1;
        OPTIONAL_PARAM *arg = new (NOTHROW) OPTIONAL_PARAM;
        if (arg == NULL) {
            res = krnl::RESULT_ERR_NOT_ENOUGH_MEM;
            goto out;
        }
        args.move_to(&arg->parsed_inner_args);
        *param_out = arg;
    } else if (*next_fmt_char == '/') {
        /* Switch argument */
        next_fmt_char++;
        if (next_fmt_char >= fmt_end || !('A' <= *next_fmt_char && *next_fmt_char <= 'Z')) {
            res = krnl::RESULT_ERR_INVALID_ARG;
            goto out;
        }
        char switch_char = *next_fmt_char;
        next_fmt_char++;
        u::cmd_parser::PARAM_LIST args;
        while (next_fmt_char < fmt_end) {
            u::cmd_parser::PARAM *inner_arg;
            res = parse_param(&inner_arg, &next_fmt_char, fmt_end);
            if (res != krnl::RESULT_OK) {
                goto out;
            }
            res = args.push(&inner_arg);
            if (res != krnl::RESULT_OK) {
                delete inner_arg;
                goto out;
            }
        }
        SWITCH_PARAM *arg = new (NOTHROW) SWITCH_PARAM(switch_char);
        if (arg == NULL) {
            res = krnl::RESULT_ERR_NOT_ENOUGH_MEM;
            goto out;
        }
        args.move_to(&arg->parsed_inner_args);
        *param_out = arg;
    } else if (is_delim_char(*next_fmt_char)) {
        char delim_char = *next_fmt_char;
        next_fmt_char++;
        DELIM_PARAM *arg = new (NOTHROW) DELIM_PARAM(delim_char);
        if (arg == NULL) {
            res = krnl::RESULT_ERR_NOT_ENOUGH_MEM;
            goto out;
        }
        *param_out = arg;
    } else {
        /* Value argument */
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
            res = krnl::RESULT_ERR_INVALID_ARG;
            goto out;
        }
        long len = end_pos - start_pos;
        char *arg_name = new (NOTHROW) char[len + 1];
        if (arg_name == NULL) {
            res = krnl::RESULT_ERR_NOT_ENOUGH_MEM;
            goto out;
        }
        tb::memory::copy(arg_name, start_pos, len);
        arg_name[len] = 0;
        VALUE_PARAM *arg = new (NOTHROW) VALUE_PARAM(arg_name);
        if (arg == NULL) {
            delete[] arg_name;
            res = krnl::RESULT_ERR_NOT_ENOUGH_MEM;
            goto out;
        }
        *param_out = arg;
    }
    *fmt_cursor = next_fmt_char;
    res = krnl::RESULT_OK;
out:
    /* TODO: Clean up arguments on failure */
    return res;
}
krnl::RESULT u::cmd_parser::parse_fmt(u::cmd_parser::PARAM_LIST *params_out, char const *help_str) {
    krnl::RESULT res;
    u::cmd_parser::PARAM_LIST args;
    char const *next_fmt_char = help_str;
    while (*next_fmt_char != 0) {
        /* Skip empty lines. Each non-empty line describes one argument. */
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
        u::cmd_parser::PARAM *arg;
        res = parse_param(&arg, &next_fmt_char, fmt_end);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        if (next_fmt_char != fmt_end) {
            delete arg;
            res = krnl::RESULT_ERR_INVALID_ARG;
            goto out;
        }
        long help_len = content_end - help_start;
        arg->help = new (NOTHROW) char[help_len + 1];
        if (arg->help == NULL) {
            delete arg;
            res = krnl::RESULT_ERR_NOT_ENOUGH_MEM;
            goto out;
        }
        tb::memory::copy(arg->help, help_start, help_len);
        arg->help[help_len] = 0;
        res = args.push(&arg);
        if (res != krnl::RESULT_OK) {
            delete arg;
            goto out;
        }
        next_fmt_char = line_end;
        if (*next_fmt_char == '\n') {
            next_fmt_char++;
        }
    }
    args.move_to(params_out);
    res = krnl::RESULT_OK;
out:
    return res;
}
static krnl::RESULT parse_nested_args(char const **inner_arg, u::cmd_parser::PARAM_LIST &params) {
    krnl::RESULT res;
    char const *inner_arg_in = *inner_arg;
    /* NOTE: Everything is positional in inner args */
    for (long i = 0; i < params.len(); i++) {
        switch (params[i]->param_type()) {
        case u::cmd_parser::PARAM_TYPE_SWITCH: {
            /* doesn't seem useful, but whatever... */
            SWITCH_PARAM *switch_param = static_cast<SWITCH_PARAM *>(params[i]);
            if (inner_arg_in[0] == 0) {
                res = krnl::RESULT_ERR_INVALID_ARG;
                goto out;
            }
            if (inner_arg_in[0] != '/' || inner_arg_in[1] != switch_param->parsed_switch_char) {
                res = krnl::RESULT_ERR_INVALID_ARG;
                goto out;
            }
            inner_arg_in += 2;
            res = parse_nested_args(&inner_arg_in, switch_param->parsed_inner_args);
            if (res != krnl::RESULT_OK) {
                goto out;
            }
            switch_param->set = true;
            break;
        }
        case u::cmd_parser::PARAM_TYPE_DELIM: {
            DELIM_PARAM *delim_param = static_cast<DELIM_PARAM *>(params[i]);
            if (inner_arg_in[0] != delim_param->delim_char) {
                res = krnl::RESULT_ERR_INVALID_ARG;
                goto out;
            }
            delim_param->set = true;
            inner_arg_in = &inner_arg_in[1];
            break;
        }
        case u::cmd_parser::PARAM_TYPE_OPTIONAL: {
            OPTIONAL_PARAM *optional_param = static_cast<OPTIONAL_PARAM *>(params[i]);
            char const *optional_arg_in = inner_arg_in;
            res = parse_nested_args(&optional_arg_in, optional_param->parsed_inner_args);
            if (res == krnl::RESULT_OK) {
                inner_arg_in = optional_arg_in;
                optional_param->set = true;
            } else if (res != krnl::RESULT_ERR_INVALID_ARG) {
                goto out;
            } else {
                res = krnl::RESULT_OK;
            }
            break;
        }
        case u::cmd_parser::PARAM_TYPE_VALUE: {
            VALUE_PARAM *value_param = static_cast<VALUE_PARAM *>(params[i]);
            char const *start_pos = inner_arg_in;
            char const *end_pos = inner_arg_in;
            while (*end_pos != 0 && !is_delim_char(*end_pos)) {
                end_pos++;
            }
            long len = end_pos - start_pos;
            if (len == 0) {
                res = krnl::RESULT_ERR_INVALID_ARG;
                goto out;
            }
            char *arg_value = new (NOTHROW) char[len + 1];
            if (arg_value == NULL) {
                res = krnl::RESULT_ERR_NOT_ENOUGH_MEM;
                goto out;
            }
            tb::memory::copy(arg_value, start_pos, len);
            arg_value[len] = 0;
            inner_arg_in = end_pos;
            delete[] value_param->parsed_value;
            value_param->parsed_value = arg_value;
            break;
        }
        }
    }
    *inner_arg = inner_arg_in;
    res = krnl::RESULT_OK;
out:
    return res;
}
krnl::RESULT u::cmd_parser::parse_args(ARG_LIST const &raw_args, u::cmd_parser::PARAM_LIST &params) {
    /* Handle switch arguments */
    for (long i = 0; i < raw_args.len(); i++) {
        if (raw_args[i][0] != '/') {
            continue;
        }
        char switch_char = raw_args[i][1];
        if (switch_char == 0) {
            return krnl::RESULT_ERR_INVALID_ARG;
        }
        SWITCH_PARAM *param = NULL;
        for (long i = 0; i < params.len(); i++) {
            if (params[i]->param_type() == u::cmd_parser::PARAM_TYPE_SWITCH) {
                param = static_cast<SWITCH_PARAM *>(params[i]);
                if (param->parsed_switch_char == switch_char) {
                    break;
                } else {
                    param = NULL;
                }
            }
        }
        if (param == NULL) {
            return krnl::RESULT_ERR_INVALID_ARG;
        }
        param->set = true;
        char const *inner_arg_raw = &raw_args[i][2];
        krnl::RESULT res = parse_nested_args(&inner_arg_raw, param->parsed_inner_args);
        if (res != krnl::RESULT_OK) {
            return res;
        }
        if (inner_arg_raw[0] != 0) {
            return krnl::RESULT_ERR_INVALID_ARG;
        }
    }
    /* Handle positional arguments */
    long param_idx = 0;
    for (long i = 0; i < raw_args.len(); i++) {
        if (raw_args[i][0] == '/') {
            continue;
        }
        VALUE_PARAM *value_param = NULL;
        OPTIONAL_PARAM *optional_param = NULL;
        for (; param_idx < params.len(); param_idx++) {
            switch (params[param_idx]->param_type()) {
            case u::cmd_parser::PARAM_TYPE_VALUE:
                value_param = static_cast<VALUE_PARAM *>(params[param_idx]);
                break;
            case u::cmd_parser::PARAM_TYPE_OPTIONAL:
                optional_param = static_cast<OPTIONAL_PARAM *>(params[param_idx]);
                break;
            default:
                continue;
            }
            break;
        }
        if (value_param == NULL && optional_param == NULL) {
            return krnl::RESULT_ERR_INVALID_ARG;
        } else if (value_param != NULL) {
            char *value = tb::string::strdup(raw_args[i]);
            if (value == NULL) {
                return krnl::RESULT_ERR_NOT_ENOUGH_MEM;
            }
            delete[] value_param->parsed_value;
            value_param->parsed_value = value;
        } else if (optional_param != NULL) {
            char const *inner_arg_raw = raw_args[i];
            krnl::RESULT res = parse_nested_args(&inner_arg_raw, optional_param->parsed_inner_args);
            if (res == krnl::RESULT_ERR_INVALID_ARG) {
                i--;
                param_idx++;
                continue;
            } else if (res != krnl::RESULT_OK) {
                return res;
            }
            if (inner_arg_raw[0] != 0) {
                return krnl::RESULT_ERR_INVALID_ARG;
            }
            optional_param->set = true;
        }
        param_idx++;
    }
    for (long i = 0; i < params.len(); i++) {
        if (params[i]->param_type() == u::cmd_parser::PARAM_TYPE_VALUE) {
            VALUE_PARAM *param = static_cast<VALUE_PARAM *>(params[i]);
            if (param->parsed_value == NULL) {
                return krnl::RESULT_ERR_INVALID_ARG;
            }
        }
    }
    return krnl::RESULT_OK;
}

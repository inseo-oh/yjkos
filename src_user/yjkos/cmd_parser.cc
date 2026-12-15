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
    char const *value() const { return this->parsed_value; }
    bool is_set() const { return this->parsed_value != NULL; }

    char *name;
    char *parsed_value;
};
struct SWITCH_PARAM : u::cmd_parser::PARAM {
    SWITCH_PARAM(char switch_char) : parsed_switch_char(switch_char), set(false) {}
    u::cmd_parser::PARAM_TYPE param_type() const { return u::cmd_parser::PARAM_TYPE_SWITCH; }
    bool is_set() const { return this->set; }
    char switch_char() const { return this->parsed_switch_char; }
    u::cmd_parser::PARAM_LIST const *inner_args() const { return &this->parsed_inner_args; }

    u::cmd_parser::PARAM_LIST parsed_inner_args;
    char parsed_switch_char;
    bool set;
};
struct OPTIONAL_PARAM : u::cmd_parser::PARAM {
    OPTIONAL_PARAM() : set(false) {}
    u::cmd_parser::PARAM_TYPE param_type() const { return u::cmd_parser::PARAM_TYPE_OPTIONAL; }
    bool is_set() const { return this->set; }
    u::cmd_parser::PARAM_LIST const *inner_args() const { return &this->parsed_inner_args; }

    u::cmd_parser::PARAM_LIST parsed_inner_args;
    bool set;
};
struct DELIM_PARAM : u::cmd_parser::PARAM {
    DELIM_PARAM(char delim_char) : delim_char(delim_char), set(false) {}
    u::cmd_parser::PARAM_TYPE param_type() const { return u::cmd_parser::PARAM_TYPE_DELIM; }
    bool is_set() const { return this->set; }
    u::cmd_parser::PARAM_LIST const *inner_args() const { return &this->parsed_inner_args; }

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
static krnl::RESULT parse_param(u::cmd_parser::PARAM **arg_out, char const **str, char const *end) {
    krnl::RESULT res;
    char const *next_str = *str;
    if (next_str >= end) {
        res = krnl::RESULT_ERR_INVALID_ARGUMENT;
        goto out;
    }
    if (*next_str == '[') {
        next_str++;
        /* Optional argument */
        char const *optional_end = next_str;
        long optional_depth = 1;
        while (optional_end < end && optional_depth > 0) {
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
            res = krnl::RESULT_ERR_INVALID_ARGUMENT;
            goto out;
        }
        u::cmd_parser::PARAM_LIST args;
        while (next_str < optional_end) {
            u::cmd_parser::PARAM *inner_arg;
            res = parse_param(&inner_arg, &next_str, optional_end);
            if (res != krnl::RESULT_OK) {
                goto out;
            }
            res = args.push(&inner_arg);
            if (res != krnl::RESULT_OK) {
                delete inner_arg;
                goto out;
            }
        }
        if (next_str != optional_end) {
            res = krnl::RESULT_ERR_INVALID_ARGUMENT;
            goto out;
        }
        next_str = optional_end + 1;
        OPTIONAL_PARAM *arg = new (NOTHROW) OPTIONAL_PARAM;
        if (arg == NULL) {
            res = krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
            goto out;
        }
        args.move_to(&arg->parsed_inner_args);
        *arg_out = arg;
    } else if (*next_str == '/') {
        /* Switch argument */
        next_str++;
        if (next_str >= end || !('A' <= *next_str && *next_str <= 'Z')) {
            res = krnl::RESULT_ERR_INVALID_ARGUMENT;
            goto out;
        }
        char switch_char = *next_str;
        next_str++;
        u::cmd_parser::PARAM_LIST args;
        while (next_str < end) {
            u::cmd_parser::PARAM *inner_arg;
            res = parse_param(&inner_arg, &next_str, end);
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
            res = krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
            goto out;
        }
        args.move_to(&arg->parsed_inner_args);
        *arg_out = arg;
    } else if (is_delim_char(*next_str)) {
        char delim_char = *next_str;
        next_str++;
        DELIM_PARAM *arg = new (NOTHROW) DELIM_PARAM(delim_char);
        if (arg == NULL) {
            res = krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
            goto out;
        }
        *arg_out = arg;
    } else {
        /* Value argument */
        char const *start_pos = next_str;
        char const *end_pos = NULL;
        while (('a' <= *next_str && *next_str <= 'z') ||
               ('A' <= *next_str && *next_str <= 'Z') ||
               ('0' <= *next_str && *next_str <= '9') ||
               *next_str == '_') {
            next_str++;
            end_pos = next_str;
        }
        if (end_pos == NULL) {
            res = krnl::RESULT_ERR_INVALID_ARGUMENT;
            goto out;
        }
        long len = end_pos - start_pos;
        char *arg_name = new (NOTHROW) char[len + 1];
        if (arg_name == NULL) {
            res = krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
            goto out;
        }
        tb::memory::copy(arg_name, start_pos, len);
        arg_name[len] = 0;
        VALUE_PARAM *arg = new (NOTHROW) VALUE_PARAM(arg_name);
        if (arg == NULL) {
            delete[] arg_name;
            res = krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
            goto out;
        }
        *arg_out = arg;
    }
    *str = next_str;
    res = krnl::RESULT_OK;
out:
    /* TODO: Clean up arguments on failure */
    return res;
}
krnl::RESULT u::cmd_parser::parse_format(u::cmd_parser::PARAM_LIST *args_out, char const *help_str) {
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
        char const *format_end = line_start;
        while (format_end < content_end && *format_end != ' ') {
            format_end++;
        }
        char const *help_start = format_end < content_end ? format_end + 1 : content_end;
        u::cmd_parser::PARAM *arg;
        res = parse_param(&arg, &next_fmt_char, format_end);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        if (next_fmt_char != format_end) {
            delete arg;
            res = krnl::RESULT_ERR_INVALID_ARGUMENT;
            goto out;
        }
        long help_len = content_end - help_start;
        arg->help = new (NOTHROW) char[help_len + 1];
        if (arg->help == NULL) {
            delete arg;
            res = krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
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
    args.move_to(args_out);
    res = krnl::RESULT_OK;
out:
    return res;
}
static krnl::RESULT parse_inner_args(char const **inner_arg, u::cmd_parser::PARAM_LIST &params) {
    krnl::RESULT res;
    char const *inner_arg_in = *inner_arg;
    /* NOTE: Everything is positional in inner args */
    for (long i = 0; i < params.len(); i++) {
        switch (params[i]->param_type()) {
        case u::cmd_parser::PARAM_TYPE_SWITCH: {
            /* doesn't seem useful, but whatever... */
            SWITCH_PARAM *sparam = static_cast<SWITCH_PARAM *>(params[i]);
            if (inner_arg_in[0] == 0) {
                res = krnl::RESULT_ERR_INVALID_ARGUMENT;
                goto out;
            }
            if (inner_arg_in[0] != '/' || inner_arg_in[1] != sparam->parsed_switch_char) {
                res = krnl::RESULT_ERR_INVALID_ARGUMENT;
                goto out;
            }
            inner_arg_in += 2;
            res = parse_inner_args(&inner_arg_in, sparam->parsed_inner_args);
            if (res != krnl::RESULT_OK) {
                goto out;
            }
            sparam->set = true;
            break;
        }
        case u::cmd_parser::PARAM_TYPE_DELIM: {
            DELIM_PARAM *dparam = static_cast<DELIM_PARAM *>(params[i]);
            if (inner_arg_in[0] != dparam->delim_char) {
                res = krnl::RESULT_ERR_INVALID_ARGUMENT;
                goto out;
            }
            dparam->set = true;
            inner_arg_in = &inner_arg_in[1];
            break;
        }
        case u::cmd_parser::PARAM_TYPE_OPTIONAL: {
            OPTIONAL_PARAM *oparam = static_cast<OPTIONAL_PARAM *>(params[i]);
            char const *optional_arg_in = inner_arg_in;
            res = parse_inner_args(&optional_arg_in, oparam->parsed_inner_args);
            if (res == krnl::RESULT_OK) {
                inner_arg_in = optional_arg_in;
                oparam->set = true;
            } else if (res != krnl::RESULT_ERR_INVALID_ARGUMENT) {
                goto out;
            } else {
                res = krnl::RESULT_OK;
            }
            break;
        }
        case u::cmd_parser::PARAM_TYPE_VALUE: {
            VALUE_PARAM *vparam = static_cast<VALUE_PARAM *>(params[i]);
            char const *start_pos = inner_arg_in;
            char const *end_pos = inner_arg_in;
            while (*end_pos != 0 && !is_delim_char(*end_pos)) {
                end_pos++;
            }
            long len = end_pos - start_pos;
            if (len == 0) {
                res = krnl::RESULT_ERR_INVALID_ARGUMENT;
                goto out;
            }
            char *arg_value = new (NOTHROW) char[len + 1];
            if (arg_value == NULL) {
                res = krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
                goto out;
            }
            tb::memory::copy(arg_value, start_pos, len);
            arg_value[len] = 0;
            inner_arg_in = end_pos;
            delete[] vparam->parsed_value;
            vparam->parsed_value = arg_value;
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
            return krnl::RESULT_ERR_INVALID_ARGUMENT;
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
            return krnl::RESULT_ERR_INVALID_ARGUMENT;
        }
        param->set = true;
        char const *inner_arg_raw = &raw_args[i][2];
        krnl::RESULT res = parse_inner_args(&inner_arg_raw, param->parsed_inner_args);
        if (res != krnl::RESULT_OK) {
            return res;
        }
        if (inner_arg_raw[0] != 0) {
            return krnl::RESULT_ERR_INVALID_ARGUMENT;
        }
    }
    /* Handle positional arguments */
    long param_idx = 0;
    for (long i = 0; i < raw_args.len(); i++) {
        if (raw_args[i][0] == '/') {
            continue;
        }
        VALUE_PARAM *vparam = NULL;
        OPTIONAL_PARAM *oparam = NULL;
        for (; param_idx < params.len(); param_idx++) {
            switch (params[param_idx]->param_type()) {
            case u::cmd_parser::PARAM_TYPE_VALUE:
                vparam = static_cast<VALUE_PARAM *>(params[param_idx]);
                break;
            case u::cmd_parser::PARAM_TYPE_OPTIONAL:
                oparam = static_cast<OPTIONAL_PARAM *>(params[param_idx]);
                break;
            default:
                continue;
            }
            break;
        }
        if (vparam == NULL && oparam == NULL) {
            return krnl::RESULT_ERR_INVALID_ARGUMENT;
        } else if (vparam != NULL) {
            char *value = tb::string::strdup(raw_args[i]);
            if (value == NULL) {
                return krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
            }
            delete[] vparam->parsed_value;
            vparam->parsed_value = value;
        } else if (oparam != NULL) {
            char const *inner_arg_raw = raw_args[i];
            krnl::RESULT res = parse_inner_args(&inner_arg_raw, oparam->parsed_inner_args);
            if (res == krnl::RESULT_ERR_INVALID_ARGUMENT) {
                i--;
                param_idx++;
                continue;
            } else if (res != krnl::RESULT_OK) {
                return res;
            }
            if (inner_arg_raw[0] != 0) {
                return krnl::RESULT_ERR_INVALID_ARGUMENT;
            }
            oparam->set = true;
        }
        param_idx++;
    }
    for (long i = 0; i < params.len(); i++) {
        if (params[i]->param_type() == u::cmd_parser::PARAM_TYPE_VALUE) {
            VALUE_PARAM *param = static_cast<VALUE_PARAM *>(params[i]);
            if (param->parsed_value == NULL) {
                return krnl::RESULT_ERR_INVALID_ARGUMENT;
            }
        }
    }
    return krnl::RESULT_OK;
}

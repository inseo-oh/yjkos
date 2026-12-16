/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

#ifndef USER_YJKOS_CMD_PARSER_H__
#define USER_YJKOS_CMD_PARSER_H__
#include "command/cmds.hh"
#include <kernel/result.hh>
#include <stddef.h>
#include <vector.hh>

namespace u {

namespace cmd_parser {

enum PARAM_TYPE {
    PARAM_TYPE_VALUE,
    PARAM_TYPE_SWITCH,
    PARAM_TYPE_OPTIONAL,
    PARAM_TYPE_DELIM
};
struct PARAM_LIST;

struct PARAM {
    PARAM() : help(NULL) {}
    virtual ~PARAM() { delete[] help; }
    virtual PARAM_TYPE param_type() const = 0;
    virtual char const *text_value() const { return NULL; }
    virtual bool is_set() const { return false; }
    virtual char switch_char() const { return 0; }
    virtual PARAM_LIST const *get_parsed_inner_args() const { return NULL; }

    char *help;
};

struct PARAM_LIST : public tb::VECTOR<PARAM *> {
    ~PARAM_LIST();
};

krnl::RESULT parse_fmt(PARAM_LIST *params_out, char const *help_str);
krnl::RESULT parse_args(ARG_LIST const &raw_args, u::cmd_parser::PARAM_LIST &params);

} // namespace cmd_parser

} // namespace u

#endif

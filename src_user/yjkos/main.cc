/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "command/command.hh"
#include "cmd_parser.hh"
#include "disk.hh"
#include "disk_ata.hh"
#include "ps2.hh"
#include <kernel/result.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.hh>
#include <toolbox/base.hh>
#include <toolbox/ctors.hh>
#include <toolbox/string.hh>
#include <user/system.hh>
#include <user/term.hh>
#include <vector.hh>

static void test_cmd_parser(void);
static void append_test_arg(ARG_LIST *args, char const *value);
static void assert_parser_result(krnl::RESULT actual, krnl::RESULT expected, char const *test_name);

extern "C" void _start(void) {
    tb::run_constructors();
    test_cmd_parser();
    u::term::init();
    tb_printf("Starting YJK/OS...\n");
    u::term::flush();
    u::ps2::init();
    u::disk_ata::init();
    u::disk::discover_partitions();
    u::term::flush();
    u::command::run();
    while (1) {
    }
}

static void test_cmd_parser(void) {
    u::cmd_parser::PARAM_LIST params;
    krnl::RESULT res = u::cmd_parser::parse_fmt(&params, "/X:VALUE value\n");
    assert_parser_result(res, krnl::RESULT_OK, "parse switch format");

    ARG_LIST args;
    append_test_arg(&args, "/X:hello");

    res = u::cmd_parser::parse_args(args, params);
    assert_parser_result(res, krnl::RESULT_OK, "parse switch value");
    tb_assert(params[0]->param_type() == u::cmd_parser::PARAM_TYPE_SWITCH);
    tb_assert(params[0]->is_set());
    u::cmd_parser::PARAM_LIST const *inner_args = params[0]->get_parsed_inner_args();
    tb_assert(inner_args != NULL);
    tb_assert(inner_args->len() == 2);
    tb_assert((*inner_args)[0]->param_type() == u::cmd_parser::PARAM_TYPE_DELIM);
    tb_assert((*inner_args)[0]->is_set());
    tb_assert((*inner_args)[1]->param_type() == u::cmd_parser::PARAM_TYPE_VALUE);
    tb_assert((*inner_args)[1]->is_set());
    tb_assert(tb::string::strcmp((*inner_args)[1]->text_value(), "hello") == 0);

    u::cmd_parser::PARAM_LIST invalid_params;
    res = u::cmd_parser::parse_fmt(&invalid_params, "/X:VALUE value\n");
    assert_parser_result(res, krnl::RESULT_OK, "parse format for trailing-input case");
    ARG_LIST invalid_args;
    append_test_arg(&invalid_args, "/X:hello:extra");
    res = u::cmd_parser::parse_args(invalid_args, invalid_params);
    assert_parser_result(res, krnl::RESULT_ERR_INVALID_ARG, "reject trailing switch input");

    u::cmd_parser::PARAM_LIST positional_params;
    res = u::cmd_parser::parse_fmt(&positional_params, "VALUE path\n");
    assert_parser_result(res, krnl::RESULT_OK, "parse positional format");
    ARG_LIST positional_args;
    append_test_arg(&positional_args, "A:\\FILE.TXT");
    res = u::cmd_parser::parse_args(positional_args, positional_params);
    assert_parser_result(res, krnl::RESULT_OK, "parse positional value");
    tb_assert(tb::string::strcmp(positional_params[0]->text_value(), "A:\\FILE.TXT") == 0);

    u::cmd_parser::PARAM_LIST missing_value_params;
    res = u::cmd_parser::parse_fmt(&missing_value_params, "VALUE path\n");
    assert_parser_result(res, krnl::RESULT_OK, "parse format for missing-value case");
    ARG_LIST no_args;
    res = u::cmd_parser::parse_args(no_args, missing_value_params);
    assert_parser_result(res, krnl::RESULT_ERR_INVALID_ARG, "reject missing required value");

    u::cmd_parser::PARAM_LIST optional_params;
    res = u::cmd_parser::parse_fmt(&optional_params, "[:VALUE] optional\nVALUE required\n");
    assert_parser_result(res, krnl::RESULT_OK, "parse optional format");
    ARG_LIST optional_args;
    append_test_arg(&optional_args, "required");
    res = u::cmd_parser::parse_args(optional_args, optional_params);
    assert_parser_result(res, krnl::RESULT_OK, "parse omitted optional value");
    tb_assert(!optional_params[0]->is_set());
    tb_assert(tb::string::strcmp(optional_params[1]->text_value(), "required") == 0);

    u::cmd_parser::PARAM_LIST nested_params;
    res = u::cmd_parser::parse_fmt(&nested_params, "/X[/Y:VALUE] nested\n");
    assert_parser_result(res, krnl::RESULT_OK, "parse nested format");
    ARG_LIST nested_args;
    append_test_arg(&nested_args, "/X/Y:deep");
    res = u::cmd_parser::parse_args(nested_args, nested_params);
    assert_parser_result(res, krnl::RESULT_OK, "parse nested switch and optional");
    tb_assert(nested_params[0]->is_set());
    u::cmd_parser::PARAM_LIST const *nested_switch_args = nested_params[0]->get_parsed_inner_args();
    tb_assert(nested_switch_args != NULL && nested_switch_args->len() == 1);
    tb_assert((*nested_switch_args)[0]->param_type() == u::cmd_parser::PARAM_TYPE_OPTIONAL);
    tb_assert((*nested_switch_args)[0]->is_set());
    u::cmd_parser::PARAM_LIST const *nested_optional_args = (*nested_switch_args)[0]->get_parsed_inner_args();
    tb_assert(nested_optional_args != NULL && nested_optional_args->len() == 1);
    tb_assert((*nested_optional_args)[0]->param_type() == u::cmd_parser::PARAM_TYPE_SWITCH);
    tb_assert((*nested_optional_args)[0]->is_set());
    u::cmd_parser::PARAM_LIST const *nested_value_args = (*nested_optional_args)[0]->get_parsed_inner_args();
    tb_assert(nested_value_args != NULL && nested_value_args->len() == 2);
    tb_assert(tb::string::strcmp((*nested_value_args)[1]->text_value(), "deep") == 0);

    u::cmd_parser::PARAM_LIST optional_value_params;
    res = u::cmd_parser::parse_fmt(&optional_value_params, "[:VALUE] optional\n");
    assert_parser_result(res, krnl::RESULT_OK, "parse optional-value format");
    ARG_LIST present_optional_args;
    append_test_arg(&present_optional_args, ":present");
    res = u::cmd_parser::parse_args(present_optional_args, optional_value_params);
    assert_parser_result(res, krnl::RESULT_OK, "parse present optional value");
    tb_assert(optional_value_params[0]->is_set());
    u::cmd_parser::PARAM_LIST const *optional_inner_args = optional_value_params[0]->get_parsed_inner_args();
    tb_assert(optional_inner_args != NULL && optional_inner_args->len() == 2);
    tb_assert(tb::string::strcmp((*optional_inner_args)[1]->text_value(), "present") == 0);

    u::cmd_parser::PARAM_LIST invalid_fmt_params;
    res = u::cmd_parser::parse_fmt(&invalid_fmt_params, "/x invalid switch\n");
    assert_parser_result(res, krnl::RESULT_ERR_INVALID_ARG, "reject invalid switch format");

    u::cmd_parser::PARAM_LIST unknown_switch_params;
    res = u::cmd_parser::parse_fmt(&unknown_switch_params, "/X switch\n");
    assert_parser_result(res, krnl::RESULT_OK, "parse format for unknown-switch case");
    ARG_LIST unknown_switch_args;
    append_test_arg(&unknown_switch_args, "/Z");
    res = u::cmd_parser::parse_args(unknown_switch_args, unknown_switch_params);
    assert_parser_result(res, krnl::RESULT_ERR_INVALID_ARG, "reject unknown switch");

    u::cmd_parser::PARAM_LIST missing_switch_value_params;
    res = u::cmd_parser::parse_fmt(&missing_switch_value_params, "/X:VALUE value\n");
    assert_parser_result(res, krnl::RESULT_OK, "parse format for missing-switch-value case");
    ARG_LIST missing_switch_value_args;
    append_test_arg(&missing_switch_value_args, "/X");
    res = u::cmd_parser::parse_args(missing_switch_value_args, missing_switch_value_params);
    assert_parser_result(res, krnl::RESULT_ERR_INVALID_ARG, "reject missing switch value");

    u::cmd_parser::PARAM_LIST no_inner_params;
    res = u::cmd_parser::parse_fmt(&no_inner_params, "/Q switch\n");
    assert_parser_result(res, krnl::RESULT_OK, "parse switch-only format");
    ARG_LIST no_inner_args;
    append_test_arg(&no_inner_args, "/Q");
    res = u::cmd_parser::parse_args(no_inner_args, no_inner_params);
    assert_parser_result(res, krnl::RESULT_OK, "parse switch without inner arguments");
    tb_assert(no_inner_params[0]->is_set());

    char const *long_help =
        "VALUE Input file to read\n"
        "VALUE Output file to create\n"
        "/R Recursively process subdirectories\n"
        "/F:VALUE Include files matching this filter\n"
        "/E[:VALUE] Optionally filter by extension\n"
        "/X[/Y:VALUE] Enable nested processing with a value\n"
        "[/A:VALUE] optional Optional alternate input\n"
        "/Z[VALUE] Optional mode name for this switch\n";
    u::cmd_parser::PARAM_LIST long_params;
    res = u::cmd_parser::parse_fmt(&long_params, long_help);
    assert_parser_result(res, krnl::RESULT_OK, "parse long help text");
    tb_assert(long_params.len() == 8);
    tb_assert(tb::string::strcmp(long_params[0]->help, "Input file to read") == 0);
    tb_assert(tb::string::strcmp(long_params[7]->help, "Optional mode name for this switch") == 0);
    tb_assert(long_params[0]->param_type() == u::cmd_parser::PARAM_TYPE_VALUE);
    tb_assert(long_params[4]->param_type() == u::cmd_parser::PARAM_TYPE_SWITCH);
    tb_assert(long_params[4]->get_parsed_inner_args() != NULL);
    tb_assert((*long_params[4]->get_parsed_inner_args())[0]->param_type() == u::cmd_parser::PARAM_TYPE_OPTIONAL);
    tb_assert(long_params[5]->param_type() == u::cmd_parser::PARAM_TYPE_SWITCH);
    tb_assert((*long_params[5]->get_parsed_inner_args())[0]->param_type() == u::cmd_parser::PARAM_TYPE_OPTIONAL);
}

static void append_test_arg(ARG_LIST *args, char const *value) {
    char *arg = tb::string::strdup(value);
    tb_assert(arg != NULL);
    krnl::RESULT res = args->append_owned(arg);
    tb_assert(res == krnl::RESULT_OK);
}

static void assert_parser_result(krnl::RESULT actual, krnl::RESULT expected, char const *test_name) {
    if (actual != expected) {
        tb_printf("cmd_parser test failed: %s (got 0x%x, expected 0x%x)\n", test_name, (unsigned int)actual, (unsigned int)expected);
        while (1) {
        }
    }
}

/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "../fs.hh"
#include "cmds.hh"
#include "command.hh"
#include <kernel/result.hh>
#include <new.hh>
#include <stddef.h>
#include <toolbox/base.hh>
#include <toolbox/string.hh>
#include <vector.hh>

static krnl::RESULT param(COMPLETION_PROVIDER **completion_provider_out, ARG_LIST const &args, long arg_idx) {
    (void)args;
    *completion_provider_out = NULL;
    switch (arg_idx) {
    case 0:
        static KEYWORD const help_keywords[] = {{"/?", "Shows help"}};
        keyword_param(completion_provider_out, help_keywords);
        break;
    }
    return krnl::RESULT_OK;
}

static krnl::RESULT change_dir(char const *path) {
    krnl::RESULT res;
    char *new_cwd = NULL;
    if (path == NULL || u::command::s_cwd == NULL) {
        res = krnl::RESULT_ERR_INVALID_ARG;
        goto out;
    }

    /* Resolve relative input against the current directory. */
    res = u::fs::make_abs_path(&new_cwd, path, u::command::s_cwd);
    if (res != krnl::RESULT_OK) {
        goto out;
    }

    /* Change the shell directory only after confirming the target is a directory. */
    {
        tb::VECTOR<u::fs::DIRENT *> entries;
        res = u::fs::read_dir(&entries, new_cwd);
        u::fs::free_dirents(&entries);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
    }
    delete[] u::command::s_cwd;
    u::command::s_cwd = new_cwd;
    new_cwd = NULL;
    res = krnl::RESULT_OK;
out:
    delete[] new_cwd;
    return res;
}

static void execute(ARG_LIST const &args) {
    if (args.len() == 0) {
        tb_printf("%s\n", u::command::s_cwd != NULL ? u::command::s_cwd : "A:\\");
        return;
    }
    if (args.len() == 1 && tb::string::strcmp(args[0], "/?") == 0) {
        tb_printf("Changes the current directory. Usage: cd [path]\n");
        return;
    }
    if (args.len() != 1) {
        tb_printf("%s\n", krnl::strerror(krnl::RESULT_ERR_SH_INVALID_NAME_OR_ARGS));
        return;
    }
    krnl::RESULT res = change_dir(args[0]);
    if (res != krnl::RESULT_OK) {
        tb_printf("%s\n", krnl::strerror(res));
    }
}

CMD cmd_cd = {
    "cd",
    "Changes the current directory.",
    param,
    execute,
};

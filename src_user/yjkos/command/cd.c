// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include "../fs.h"
#include "cmds.h"
#include "command.h"
#include <kernel/result.h>
#include <toolbox/heap.h>
#include <stddef.h>
#include <toolbox/base.h>
#include <toolbox/heap.h>
#include <string.h>
#include <vector.h>

static RESULT param(COMPLETION_PROVIDER **completion_provider_out, ARG_LIST const *args, long arg_idx) {
    (void)args;
    *completion_provider_out = NULL;
    switch (arg_idx) {
    case 0:
        static KEYWORD const help_keywords[] = {{"/?", "Shows help"}};
        make_keyword_param(completion_provider_out, help_keywords, sizeof(help_keywords) / sizeof(help_keywords[0]));
        break;
    }
    return RESULT_OK;
}

static RESULT change_dir(char const *path) {
    RESULT res;
    char *new_cwd = NULL;
    if (path == NULL || command_s_cwd == NULL) {
        res = RESULT_ERR_INVALID_ARG;
        goto out;
    }

    // Resolve relative input against the current directory.
    res = fs_make_abs_path(&new_cwd, path, command_s_cwd);
    if (res != RESULT_OK) {
        goto out;
    }

    // Change the shell directory only after confirming the target is a directory.
    {
        FS_DIRENT_VECTOR entries = {0};
        res = fs_read_dir(&entries, new_cwd);
        fs_free_dirents(&entries);
        if (res != RESULT_OK) {
            goto out;
        }
    }
    heap_free(command_s_cwd);
    command_s_cwd = new_cwd;
    new_cwd = NULL;
    res = RESULT_OK;
out:
    heap_free(new_cwd);
    return res;
}

static void execute(ARG_LIST const *args) {
    if (args->values.len == 0) {
        printf("%s\n", command_s_cwd != NULL ? command_s_cwd : "A:\\");
        return;
    }
    if (args->values.len == 1 && strcmp(args->values.data[0], "/?") == 0) {
        printf("Changes the current directory. Usage: cd [path]\n");
        return;
    }
    if (args->values.len != 1) {
        printf("%s\n", strerror(RESULT_ERR_SH_INVALID_NAME_OR_ARGS));
        return;
    }
    RESULT res = change_dir(args->values.data[0]);
    if (res != RESULT_OK) {
        printf("%s\n", strerror(res));
    }
}

CMD cmd_cd = {
    "cd",
    "Changes the current directory.",
    param,
    execute,
};

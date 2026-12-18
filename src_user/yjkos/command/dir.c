// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include "../fs.h"
#include "cmds.h"
#include "command.h"
#include <kernel/result.h>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/base.h>
#include <string.h>
#include <user/syscall.h>
#include <vector.h>

static RESULT param(COMPLETION_PROVIDER **completion_provider_out, ARG_LIST const *args, long arg_idx) {
    (void)args;
    (void)arg_idx;
    *completion_provider_out = NULL;
    switch (arg_idx) {
    case 0:
        static KEYWORD const help_keywords[] = {{"/?", "Shows help"}};
        make_keyword_param(completion_provider_out, help_keywords, sizeof(help_keywords) / sizeof(help_keywords[0]));
        break;
    }
    return RESULT_OK;
}

static void execute(ARG_LIST const *args) {
    (void)args;
    char const *path;
    if (args->values.len == 0) {
        path = command_s_cwd;
    } else {
        path = args->values.data[0];
    }
    FS_DIRENT_VECTOR entries = {0};
    char drive_letter = '?';
    FS_VOLUME_INFO volume_info;
    long size_sum = 0;
    RESULT res = fs_get_drive_letter(&drive_letter, path);
    if (res != RESULT_OK) {
        goto out;
    }
    res = fs_get_volume_info(&volume_info, path);
    if (res != RESULT_OK) {
        goto out;
    }
    res = fs_read_dir(&entries, path);
    if (res != RESULT_OK) {
        goto out;
    }
    printf(" Volume in drive %c has", drive_letter);
    if (volume_info.label[0] == 0) {
        printf(" no label");
    } else {
        printf("label %s", volume_info.label);
    }
    printf("\n");
    printf(" Volume Serial Number is %04lX-%04lX\n", (long)(volume_info.serial_num >> 16) & 0xffff, (long)volume_info.serial_num & 0xffff);
    printf("Directory for %s\n", path);
    printf("\n");
    for (long i = 0; i < entries.len; i++) {
        printf("%-12s ", entries.data[i]->file_name);
        printf("%10ld ", (long)entries.data[i]->size_bytes);
        printf("%04d-%02d-%02d  ", entries.data[i]->last_modified.year, entries.data[i]->last_modified.month, entries.data[i]->last_modified.day);
        printf("%02d:%02d\n", entries.data[i]->last_modified.hour, entries.data[i]->last_modified.minute);
        size_sum += entries.data[i]->size_bytes;
    }
    printf("%9ld files %18ld bytes\n", entries.len, size_sum);
    printf("%34ld bytes free\n", (long)volume_info.free_bytes);
    res = RESULT_OK;
out:
    fs_free_dirents(&entries);
    if (res != RESULT_OK) {
        printf("%s\n", strerror(res));
    }
}

CMD cmd_dir = {
    "dir",
    "Displays a list of the files and subdirectories in the specified directory.",
    param,
    execute,
};

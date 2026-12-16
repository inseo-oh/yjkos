/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "../fs.hh"
#include "cmds.hh"
#include "command.hh"
#include <kernel/result.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/base.hh>
#include <toolbox/string.hh>
#include <user/syscall.hh>
#include <vector.hh>

static krnl::RESULT param(COMPLETION_PROVIDER **completion_provider_out, ARG_LIST const &args, long arg_idx) {
    (void)args;
    (void)arg_idx;
    *completion_provider_out = NULL;
    switch (arg_idx) {
    case 0:
        static KEYWORD const help_keywords[] = {{"/?", "Shows help"}};
        keyword_param(completion_provider_out, help_keywords);
        break;
    }
    return krnl::RESULT_OK;
}

static void execute(ARG_LIST const &args) {
    (void)args;
    char const *path;
    if (args.len() == 0) {
        path = u::command::s_cwd;
    } else {
        path = args[0];
    }
    tb::VECTOR<u::fs::DIRENT *> entries;
    char drive_letter = '?';
    u::fs::VOLUME_INFO volume_info;
    long size_sum = 0;
    krnl::RESULT res = u::fs::get_drive_letter(&drive_letter, path);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    res = u::fs::get_volume_info(&volume_info, path);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    res = u::fs::read_dir(&entries, path);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    tb_printf(" Volume in drive %c has", drive_letter);
    if (volume_info.label[0] == 0) {
        tb_printf(" no label");
    } else {
        tb_printf("label %s", volume_info.label);
    }
    tb_printf("\n");
    tb_printf(" Volume Serial Number is %04lX-%04lX\n", (long)(volume_info.serial_num >> 16) & 0xffff, (long)volume_info.serial_num & 0xffff);
    tb_printf("Directory for %s\n", path);
    tb_printf("\n");
    for (long i = 0; i < entries.len(); i++) {
        tb_printf("%-12s ", entries[i]->file_name);
        tb_printf("%10ld ", (long)entries[i]->size_bytes);
        tb_printf("%04d-%02d-%02d  ", entries[i]->last_modified.year, entries[i]->last_modified.month, entries[i]->last_modified.day);
        tb_printf("%02d:%02d\n", entries[i]->last_modified.hour, entries[i]->last_modified.minute);
        size_sum += entries[i]->size_bytes;
    }
    tb_printf("%9ld files %18ld bytes\n", entries.len(), size_sum);
    tb_printf("%34ld bytes free\n", (long)volume_info.free_bytes);
    res = krnl::RESULT_OK;
out:
    u::fs::free_dirents(&entries);
    if (res != krnl::RESULT_OK) {
        tb_printf("%s\n", krnl::strerror(res));
    }
}

CMD cmd_dir = {
    "dir",
    "Displays a list of the files and subdirectories in the specified directory.",
    param,
    execute,
};

/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "fs.hh"
#include "disk.hh"
#include "fs_fat.hh"
#include <kernel/result.hh>
#include <limits.h>
#include <new.hh>
#include <stddef.h>
#include <toolbox/string.hh>
#include <vector.hh>

typedef krnl::RESULT(FS_MOUNT_FUNC)(u::fs::FS **fs_out, u::disk::PARTITION &partition);

static void free_path_items(tb::VECTOR<char *> *path_items) {
    if (path_items == NULL) {
        return;
    }
    for (long i = 0; i < path_items->len(); i++) {
        delete[] (*path_items)[i];
    }
    path_items->clear();
}

static u::fs::FS *s_mounted_fs_list['z' - 'a' + 1];

static krnl::RESULT parse_drive_letter(char *drive_letter_out, bool *has_drive_prefix_out, char const *path) {
    if (drive_letter_out == NULL || has_drive_prefix_out == NULL || path == NULL) {
        return krnl::RESULT_ERR_INVALID_ARG;
    }
    *has_drive_prefix_out = path[0] != '\0' && (('a' <= path[0] && path[0] <= 'z') || ('A' <= path[0] && path[0] <= 'Z')) && path[1] == ':';
    *drive_letter_out = *has_drive_prefix_out ? path[0] : 'A';
    if ('a' <= *drive_letter_out && *drive_letter_out <= 'z') {
        *drive_letter_out -= 'a' - 'A';
    }
    return krnl::RESULT_OK;
}

krnl::RESULT u::fs::make_abs_path(char **abs_path_out, char const *path, char const *base_path) {
    krnl::RESULT res;
    char *abs_path = NULL;
    char path_drive;
    char base_drive;
    bool path_has_drive_prefix;
    bool base_has_drive_prefix;
    char const *path_tail;
    char const *base_tail;
    long path_len;
    long base_len;
    long capacity;
    long write_pos;
    if (abs_path_out == NULL) {
        res = krnl::RESULT_ERR_INVALID_ARG;
        goto out;
    }
    *abs_path_out = NULL;
    if (path == NULL || base_path == NULL) {
        res = krnl::RESULT_ERR_INVALID_ARG;
        goto out;
    }
    res = parse_drive_letter(&path_drive, &path_has_drive_prefix, path);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    res = parse_drive_letter(&base_drive, &base_has_drive_prefix, base_path);
    if (res != krnl::RESULT_OK || !base_has_drive_prefix || base_path[2] != '\\') {
        res = krnl::RESULT_ERR_INVALID_ARG;
        goto out;
    }
    path_len = tb::string::strlen(path);
    base_len = tb::string::strlen(base_path);
    if (path_len < 0 || base_len < 0 || base_len > LONG_MAX - 4 || path_len > LONG_MAX - base_len - 4) {
        res = krnl::RESULT_ERR_INVALID_ARG;
        goto out;
    }
    capacity = path_len + base_len + 4;
    abs_path = new (NOTHROW) char[capacity];
    if (abs_path == NULL) {
        res = krnl::RESULT_ERR_NOT_ENOUGH_MEM;
        goto out;
    }

    abs_path[0] = path_has_drive_prefix ? path_drive : base_drive;
    abs_path[1] = ':';
    abs_path[2] = '\\';
    write_pos = 3;
    if (path_has_drive_prefix) {
        path_tail = path + 2;
    } else if (path[0] == '\\') {
        path_tail = path;
    } else {
        base_tail = base_path + 2;
        while (*base_tail == '\\') {
            base_tail++;
        }
        while (*base_tail != '\0') {
            abs_path[write_pos] = *base_tail;
            write_pos++;
            base_tail++;
        }
        if (write_pos > 3 && abs_path[write_pos - 1] != '\\') {
            abs_path[write_pos] = '\\';
            write_pos++;
        }
        path_tail = path;
    }
    while (*path_tail != '\0') {
        abs_path[write_pos] = *path_tail;
        write_pos++;
        path_tail++;
    }
    abs_path[write_pos] = '\0';

    {
        long read_pos = 3;
        write_pos = 3;
        while (abs_path[read_pos] != '\0') {
            long item_start;
            long item_len;
            while (abs_path[read_pos] == '\\') {
                read_pos++;
            }
            if (abs_path[read_pos] == '\0') {
                break;
            }
            item_start = read_pos;
            while (abs_path[read_pos] != '\0' && abs_path[read_pos] != '\\') {
                read_pos++;
            }
            item_len = read_pos - item_start;
            if (item_len == 1 && abs_path[item_start] == '.') {
                continue;
            }
            if (item_len == 2 && abs_path[item_start] == '.' && abs_path[item_start + 1] == '.') {
                if (write_pos > 3) {
                    if (abs_path[write_pos - 1] == '\\') {
                        write_pos--;
                    }
                    while (write_pos > 3 && abs_path[write_pos - 1] != '\\') {
                        write_pos--;
                    }
                }
                continue;
            }
            if (write_pos > 3 && abs_path[write_pos - 1] != '\\') {
                abs_path[write_pos] = '\\';
                write_pos++;
            }
            for (long i = 0; i < item_len; i++) {
                abs_path[write_pos] = abs_path[item_start + i];
                write_pos++;
            }
        }
        abs_path[write_pos] = '\0';
    }

    *abs_path_out = abs_path;
    abs_path = NULL;
    res = krnl::RESULT_OK;
out:
    delete[] abs_path;
    return res;
}

static krnl::RESULT resolve_path_and_mount_fs(u::fs::FS **fs_out, tb::VECTOR<char *> *path_items_out, char const *path) {
    krnl::RESULT res;
    tb::VECTOR<char *> parsed_path_components;
    char *path_component = NULL;
    u::fs::FS *mounted_fs = NULL;
    char drive_letter;
    char const *path_cursor;
    bool has_drive_prefix;
    if (path == NULL || fs_out == NULL || path_items_out == NULL) {
        res = krnl::RESULT_ERR_INVALID_ARG;
        goto out;
    }
    path_cursor = path;
    res = parse_drive_letter(&drive_letter, &has_drive_prefix, path);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    if (has_drive_prefix) {
        path_cursor += 2;
    }

    while (*path_cursor != 0) {
        while (*path_cursor == '\\') {
            path_cursor++;
        }
        if (*path_cursor == 0) {
            break;
        }
        char const *path_component_start = path_cursor;
        while (*path_cursor != 0 && *path_cursor != '\\') {
            path_cursor++;
        }
        long path_component_len = (long)(path_cursor - path_component_start);
        if (path_component_len == 1 && path_component_start[0] == '.') {
            continue;
        }
        if (path_component_len == 2 && path_component_start[0] == '.' && path_component_start[1] == '.') {
            if (parsed_path_components.len() > 0) {
                delete[] parsed_path_components[parsed_path_components.len() - 1];
                parsed_path_components.pop();
            }
            continue;
        }

        path_component = new (NOTHROW) char[path_component_len + 1];
        if (path_component == NULL) {
            res = krnl::RESULT_ERR_NOT_ENOUGH_MEM;
            goto out;
        }
        for (long i = 0; i < path_component_len; i++) {
            path_component[i] = path_component_start[i];
        }
        path_component[path_component_len] = 0;
        res = parsed_path_components.push(&path_component);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        path_component = NULL;
    }
    if (s_mounted_fs_list[drive_letter - 'A'] == NULL) {
        u::disk::PARTITION *part;
        res = u::disk::get_partition(drive_letter, &part);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        res = u::fat::mount(&mounted_fs, *part);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        s_mounted_fs_list[drive_letter - 'A'] = mounted_fs;
        mounted_fs = NULL;
    }
    *fs_out = s_mounted_fs_list[drive_letter - 'A'];
    free_path_items(path_items_out);
    parsed_path_components.move_to(path_items_out);
    res = krnl::RESULT_OK;
out:
    delete[] path_component;
    delete mounted_fs;
    free_path_items(&parsed_path_components);
    return res;
}

krnl::RESULT u::fs::open_file(u::fs::OPENED_FILE **file_out, char const *path) {
    u::fs::FS *fs = NULL;
    tb::VECTOR<char *> path_items;
    krnl::RESULT res = resolve_path_and_mount_fs(&fs, &path_items, path);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    res = fs->open_file(file_out, path_items);
out:
    free_path_items(&path_items);
    return res;
}
krnl::RESULT u::fs::read_dir(tb::VECTOR<u::fs::DIRENT *> *dirents_out, char const *path) {
    u::fs::FS *fs = NULL;
    tb::VECTOR<char *> path_items;
    krnl::RESULT res = resolve_path_and_mount_fs(&fs, &path_items, path);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    res = fs->read_dir(dirents_out, path_items);
out:
    free_path_items(&path_items);
    return res;
}
krnl::RESULT u::fs::get_volume_info(u::fs::VOLUME_INFO *volume_info_out, char const *path) {
    u::fs::FS *fs = NULL;
    tb::VECTOR<char *> path_items;
    krnl::RESULT res = resolve_path_and_mount_fs(&fs, &path_items, path);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    res = fs->get_volume_info(volume_info_out);
out:
    free_path_items(&path_items);
    return res;
}
krnl::RESULT u::fs::get_drive_letter(char *drive_letter_out, char const *path) {
    bool has_drive_prefix;
    return parse_drive_letter(drive_letter_out, &has_drive_prefix, path);
}
void u::fs::OPENED_FILE::seek(long offset, SEEK_ORIGIN origin) {
    long abs_offset = this->tell();
    switch (origin) {
    case SEEK_BEG:
        abs_offset = offset;
        break;
    case SEEK_CUR:
        abs_offset = this->tell() + offset;
        break;
    case SEEK_END:
        abs_offset = this->file_size() + offset;
        break;
    default:
        return;
    }
    if (abs_offset == this->tell()) {
        return;
    } else if (abs_offset < this->tell()) {
        this->seek_beginning();
        this->seek_forward(abs_offset);
    } else {
        this->seek_forward(abs_offset - this->tell());
    }
}

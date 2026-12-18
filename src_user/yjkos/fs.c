// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include "fs.h"
#include "disk.h"
#include "fs_fat.h"
#include <kernel/result.h>
#include <limits.h>
#include <toolbox/heap.h>
#include <toolbox/heap.h>
#include <stddef.h>
#include <string.h>
#include <vector.h>

typedef RESULT (*FS_MOUNT_FUNC)(FS **fs_out, DISK_PARTITION *partition);

RESULT fs_dirent_create(FS_DIRENT **dirent_out, char const *file_name, uint8_t attrs, bool is_dir,
                        uint16_t creation_time, uint16_t creation_date, uint16_t last_accessed_date,
                        uint16_t last_modified_time, uint16_t last_modified_date,
                        FS_DATE_TIME last_modified, uint32_t size_bytes) {
    if (dirent_out == NULL || file_name == NULL) return RESULT_ERR_INVALID_ARG;
    *dirent_out = NULL;
    FS_DIRENT *entry = heap_malloc(sizeof(*entry));
    if (entry == NULL) return RESULT_ERR_NOT_ENOUGH_MEM;
    entry->file_name = strdup(file_name);
    if (entry->file_name == NULL) {
        heap_free(entry);
        return RESULT_ERR_NOT_ENOUGH_MEM;
    }
    entry->attrs = attrs;
    entry->is_dir = is_dir;
    entry->creation_time = creation_time;
    entry->creation_date = creation_date;
    entry->last_accessed_date = last_accessed_date;
    entry->last_modified_time = last_modified_time;
    entry->last_modified_date = last_modified_date;
    entry->last_modified = last_modified;
    entry->size_bytes = size_bytes;
    *dirent_out = entry;
    return RESULT_OK;
}

void fs_dirent_destroy(FS_DIRENT *self) {
    if (self == NULL) return;
    heap_free(self->file_name);
    heap_free(self);
}

void fs_free_dirents(void *entries) {
    FS_DIRENT_VECTOR *vector = entries;
    if (vector == NULL) return;
    for (long i = 0; i < vector->len; i++) fs_dirent_destroy(vector->data[i]);
    vector_clear(vector);
}

RESULT fs_opened_file_read(FS_OPENED_FILE *self, void *buf, long *count) { return self->vtable->read(self, buf, count); }
void fs_opened_file_seek_beginning(FS_OPENED_FILE *self) { self->vtable->seek_beginning(self); }
RESULT fs_opened_file_seek_forward(FS_OPENED_FILE *self, long size) { return self->vtable->seek_forward(self, size); }
long fs_opened_file_tell(FS_OPENED_FILE const *self) { return self->vtable->tell(self); }
long fs_opened_file_size(FS_OPENED_FILE const *self) { return self->vtable->file_size(self); }
void fs_opened_file_destroy(FS_OPENED_FILE *self) { if (self != NULL) self->vtable->destroy(self); }
void fs_destroy(FS *self) { if (self != NULL) self->vtable->destroy(self); }

static void free_path_items(FS_PATH_ITEMS *path_items) {
    if (path_items == NULL) {
        return;
    }
    for (long i = 0; i < path_items->len; i++) {
        heap_free(path_items->data[i]);
    }
    vector_clear(path_items);
}

static FS *s_mounted_fs_list['z' - 'a' + 1];

static RESULT parse_drive_letter(char *drive_letter_out, bool *has_drive_prefix_out, char const *path) {
    if (drive_letter_out == NULL || has_drive_prefix_out == NULL || path == NULL) {
        return RESULT_ERR_INVALID_ARG;
    }
    *has_drive_prefix_out = path[0] != '\0' && (('a' <= path[0] && path[0] <= 'z') || ('A' <= path[0] && path[0] <= 'Z')) && path[1] == ':';
    *drive_letter_out = *has_drive_prefix_out ? path[0] : 'A';
    if ('a' <= *drive_letter_out && *drive_letter_out <= 'z') {
        *drive_letter_out -= 'a' - 'A';
    }
    return RESULT_OK;
}

RESULT fs_make_abs_path(char **abs_path_out, char const *path, char const *base_path) {
    RESULT res;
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
        res = RESULT_ERR_INVALID_ARG;
        goto out;
    }
    *abs_path_out = NULL;
    if (path == NULL || base_path == NULL) {
        res = RESULT_ERR_INVALID_ARG;
        goto out;
    }
    res = parse_drive_letter(&path_drive, &path_has_drive_prefix, path);
    if (res != RESULT_OK) {
        goto out;
    }
    res = parse_drive_letter(&base_drive, &base_has_drive_prefix, base_path);
    if (res != RESULT_OK || !base_has_drive_prefix || base_path[2] != '\\') {
        res = RESULT_ERR_INVALID_ARG;
        goto out;
    }
    path_len = strlen(path);
    base_len = strlen(base_path);
    if (path_len < 0 || base_len < 0 || base_len > LONG_MAX - 4 || path_len > LONG_MAX - base_len - 4) {
        res = RESULT_ERR_INVALID_ARG;
        goto out;
    }
    capacity = path_len + base_len + 4;
    abs_path = heap_malloc(sizeof(char) * (size_t)(capacity));
    if (abs_path == NULL) {
        res = RESULT_ERR_NOT_ENOUGH_MEM;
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
    res = RESULT_OK;
out:
    heap_free(abs_path);
    return res;
}

static RESULT resolve_path_and_mount_fs(FS **fs_out, FS_PATH_ITEMS *path_items_out, char const *path) {
    RESULT res;
    FS_PATH_ITEMS parsed_path_components = {0};
    char *path_component = NULL;
    FS *mounted_fs = NULL;
    char drive_letter;
    char const *path_cursor;
    bool has_drive_prefix;
    if (path == NULL || fs_out == NULL || path_items_out == NULL) {
        res = RESULT_ERR_INVALID_ARG;
        goto out;
    }
    path_cursor = path;
    res = parse_drive_letter(&drive_letter, &has_drive_prefix, path);
    if (res != RESULT_OK) {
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
            if (parsed_path_components.len > 0) {
                heap_free(parsed_path_components.data[parsed_path_components.len - 1]);
                vector_pop(&(parsed_path_components));
            }
            continue;
        }

        path_component = heap_malloc(sizeof(char) * (size_t)(path_component_len + 1));
        if (path_component == NULL) {
            res = RESULT_ERR_NOT_ENOUGH_MEM;
            goto out;
        }
        for (long i = 0; i < path_component_len; i++) {
            path_component[i] = path_component_start[i];
        }
        path_component[path_component_len] = 0;
        res = vector_push(&(parsed_path_components), &path_component);
        if (res != RESULT_OK) {
            goto out;
        }
        path_component = NULL;
    }
    if (s_mounted_fs_list[drive_letter - 'A'] == NULL) {
        DISK_PARTITION *part;
        res = disk_get_partition(drive_letter, &part);
        if (res != RESULT_OK) {
            goto out;
        }
        res = fat_mount(&mounted_fs, part);
        if (res != RESULT_OK) {
            goto out;
        }
        s_mounted_fs_list[drive_letter - 'A'] = mounted_fs;
        mounted_fs = NULL;
    }
    *fs_out = s_mounted_fs_list[drive_letter - 'A'];
    free_path_items(path_items_out);
    vector_move_to(&(parsed_path_components), path_items_out);
    res = RESULT_OK;
out:
    heap_free(path_component);
    if (mounted_fs != NULL) fs_destroy(mounted_fs);
    free_path_items(&parsed_path_components);
    return res;
}

RESULT fs_open_file(FS_OPENED_FILE **file_out, char const *path) {
    FS *fs = NULL;
    FS_PATH_ITEMS path_items = {0};
    RESULT res = resolve_path_and_mount_fs(&fs, &path_items, path);
    if (res != RESULT_OK) {
        goto out;
    }
    res = fs->vtable->open_file(fs, file_out, &path_items);
out:
    free_path_items(&path_items);
    return res;
}
RESULT fs_read_dir(FS_DIRENT_VECTOR *dirents_out, char const *path) {
    FS *fs = NULL;
    FS_PATH_ITEMS path_items = {0};
    RESULT res = resolve_path_and_mount_fs(&fs, &path_items, path);
    if (res != RESULT_OK) {
        goto out;
    }
    res = fs->vtable->read_dir(fs, dirents_out, &path_items);
out:
    free_path_items(&path_items);
    return res;
}
RESULT fs_get_volume_info(FS_VOLUME_INFO *volume_info_out, char const *path) {
    FS *fs = NULL;
    FS_PATH_ITEMS path_items = {0};
    RESULT res = resolve_path_and_mount_fs(&fs, &path_items, path);
    if (res != RESULT_OK) {
        goto out;
    }
    res = fs->vtable->get_volume_info(fs, volume_info_out);
out:
    free_path_items(&path_items);
    return res;
}
RESULT fs_get_drive_letter(char *drive_letter_out, char const *path) {
    bool has_drive_prefix;
    return parse_drive_letter(drive_letter_out, &has_drive_prefix, path);
}
void fs_opened_file_seek(FS_OPENED_FILE *self, long offset, FS_SEEK_ORIGIN origin) {
    long abs_offset = fs_opened_file_tell(self);
    switch (origin) {
    case FS_SEEK_BEG:
        abs_offset = offset;
        break;
    case FS_SEEK_CUR:
        abs_offset = fs_opened_file_tell(self) + offset;
        break;
    case FS_SEEK_END:
        abs_offset = fs_opened_file_size(self) + offset;
        break;
    default:
        return;
    }
    if (abs_offset == fs_opened_file_tell(self)) {
        return;
    } else if (abs_offset < fs_opened_file_tell(self)) {
        fs_opened_file_seek_beginning(self);
        fs_opened_file_seek_forward(self, abs_offset);
    } else {
        fs_opened_file_seek_forward(self, abs_offset - fs_opened_file_tell(self));
    }
}

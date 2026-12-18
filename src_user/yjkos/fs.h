// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once

#include <kernel/result.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <vector.h>

typedef struct FS_DATE_TIME {
    uint16_t year;
    uint8_t month, day, hour, minute, second;
    bool valid;
} FS_DATE_TIME;

typedef struct FS_VOLUME_INFO {
    char label[12];
    uint32_t serial_num;
    uint64_t total_bytes;
    uint64_t free_bytes;
} FS_VOLUME_INFO;

typedef struct FS_DIRENT {
    char *file_name;
    uint8_t attrs;
    bool is_dir;
    uint16_t creation_time;
    uint16_t creation_date;
    uint16_t last_accessed_date;
    uint16_t last_modified_time;
    uint16_t last_modified_date;
    FS_DATE_TIME last_modified;
    uint32_t size_bytes;
} FS_DIRENT;

RESULT fs_dirent_create(FS_DIRENT **dirent_out, char const *file_name, uint8_t attrs, bool is_dir,
                        uint16_t creation_time, uint16_t creation_date, uint16_t last_accessed_date,
                        uint16_t last_modified_time, uint16_t last_modified_date,
                        FS_DATE_TIME last_modified, uint32_t size_bytes);
void fs_dirent_destroy(FS_DIRENT *self);
void fs_free_dirents(void *entries);

typedef enum FS_SEEK_ORIGIN {
    FS_SEEK_BEG,
    FS_SEEK_CUR,
    FS_SEEK_END
} FS_SEEK_ORIGIN;

typedef struct FS_OPENED_FILE FS_OPENED_FILE;
typedef struct FS FS;
typedef VECTOR(char *) FS_PATH_ITEMS;
typedef VECTOR(FS_DIRENT *) FS_DIRENT_VECTOR;

typedef struct FS_OPENED_FILE_VTABLE {
    RESULT (*read)(FS_OPENED_FILE *self, void *buf, long *byte_count_in_out);
    void (*seek_beginning)(FS_OPENED_FILE *self);
    RESULT (*seek_forward)(FS_OPENED_FILE *self, long size);
    long (*tell)(FS_OPENED_FILE const *self);
    long (*file_size)(FS_OPENED_FILE const *self);
    void (*destroy)(FS_OPENED_FILE *self);
} FS_OPENED_FILE_VTABLE;

typedef struct FS_OPENED_FILE {
    FS_OPENED_FILE_VTABLE const *vtable;
} FS_OPENED_FILE;

typedef struct FS_VTABLE {
    RESULT (*open_file)(FS *self, FS_OPENED_FILE **file_out, FS_PATH_ITEMS const *path_items);
    RESULT (*read_dir)(FS *self, void *dirents_out, FS_PATH_ITEMS const *path_items);
    RESULT (*get_volume_info)(FS *self, FS_VOLUME_INFO *volume_info_out);
    void (*destroy)(FS *self);
} FS_VTABLE;

typedef struct FS {
    FS_VTABLE const *vtable;
} FS;

RESULT fs_opened_file_read(FS_OPENED_FILE *self, void *buf, long *byte_count_in_out);
void fs_opened_file_seek_beginning(FS_OPENED_FILE *self);
RESULT fs_opened_file_seek_forward(FS_OPENED_FILE *self, long size);
long fs_opened_file_tell(FS_OPENED_FILE const *self);
long fs_opened_file_size(FS_OPENED_FILE const *self);
void fs_opened_file_seek(FS_OPENED_FILE *self, long offset, FS_SEEK_ORIGIN origin);
void fs_opened_file_destroy(FS_OPENED_FILE *self);
void fs_destroy(FS *self);

RESULT fs_open_file(FS_OPENED_FILE **file_out, char const *path);
RESULT fs_read_dir(FS_DIRENT_VECTOR *dirents_out, char const *path);
RESULT fs_get_volume_info(FS_VOLUME_INFO *volume_info_out, char const *path);
RESULT fs_get_drive_letter(char *drive_letter_out, char const *path);
RESULT fs_make_abs_path(char **abs_path_out, char const *path, char const *base_path);

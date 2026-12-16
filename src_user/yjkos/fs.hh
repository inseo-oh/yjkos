/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

#ifndef USER_YJKOS_FS_H__
#define USER_YJKOS_FS_H__
#include <kernel/result.hh>
#include <new.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/string.hh>
#include <vector.hh>

namespace u {

namespace fs {

struct DATE_TIME {
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
    bool valid;

    DATE_TIME() : year(0), month(0), day(0), hour(0), minute(0), second(0), valid(false) {}
};

struct VOLUME_INFO {
    char label[12];
    uint32_t serial_num;
    uint64_t total_bytes;
    uint64_t free_bytes;

    VOLUME_INFO() : serial_num(0), total_bytes(0), free_bytes(0) {
        for (size_t i = 0; i < sizeof(this->label); i++) {
            this->label[i] = '\0';
        }
    }
};

struct DIRENT {
    char *file_name;
    uint8_t attrs;
    bool is_dir;
    uint16_t creation_time;
    uint16_t creation_date;
    uint16_t last_accessed_date;
    uint16_t last_modified_time;
    uint16_t last_modified_date;
    DATE_TIME last_modified;
    uint32_t size_bytes;

    DIRENT() : file_name(NULL), attrs(0), is_dir(false), creation_time(0), creation_date(0), last_accessed_date(0), last_modified_time(0), last_modified_date(0), last_modified(), size_bytes(0) {}

    static krnl::RESULT create(
        DIRENT **dirent_out,
        char const *file_name,
        uint8_t attrs,
        bool is_dir,
        uint16_t creation_time,
        uint16_t creation_date,
        uint16_t last_accessed_date,
        uint16_t last_modified_time,
        uint16_t last_modified_date,
        DATE_TIME last_modified,
        uint32_t size_bytes) {
        krnl::RESULT res;
        DIRENT *dirent;
        char *file_name_copy = NULL;
        if (dirent_out == NULL || file_name == NULL) {
            res = krnl::RESULT_ERR_INVALID_ARG;
            goto out;
        }
        *dirent_out = NULL;
        file_name_copy = tb::string::strdup(file_name);
        if (file_name_copy == NULL) {
            res = krnl::RESULT_ERR_NOT_ENOUGH_MEM;
            goto out;
        }
        dirent = new (NOTHROW) DIRENT;
        if (dirent == NULL) {
            res = krnl::RESULT_ERR_NOT_ENOUGH_MEM;
            goto out;
        }
        dirent->file_name = file_name_copy;
        file_name_copy = NULL;
        dirent->attrs = attrs;
        dirent->is_dir = is_dir;
        dirent->creation_time = creation_time;
        dirent->creation_date = creation_date;
        dirent->last_accessed_date = last_accessed_date;
        dirent->last_modified_time = last_modified_time;
        dirent->last_modified_date = last_modified_date;
        dirent->last_modified = last_modified;
        dirent->size_bytes = size_bytes;
        *dirent_out = dirent;
        res = krnl::RESULT_OK;
    out:
        delete[] file_name_copy;
        return res;
    }

    ~DIRENT() {
        delete[] this->file_name;
    }
};

inline void free_dirents(tb::VECTOR<u::fs::DIRENT *> *entries) {
    if (entries == NULL) {
        return;
    }
    for (long i = 0; i < entries->len(); i++) {
        delete (*entries)[i];
    }
    entries->clear();
}

enum SEEK_ORIGIN {
    SEEK_BEG,
    SEEK_CUR,
    SEEK_END
};

struct OPENED_FILE {
    virtual ~OPENED_FILE() {}
    virtual krnl::RESULT read(void *buf, long *byte_count_in_out) = 0;
    virtual void seek_beginning() = 0;
    virtual krnl::RESULT seek_forward(long size) = 0;
    virtual long tell() const = 0;
    virtual long file_size() const = 0;
    void seek(long offset, SEEK_ORIGIN origin);
};
struct FS {
    virtual ~FS() {}
    virtual krnl::RESULT open_file(OPENED_FILE **file_out, tb::VECTOR<char *> const &path_items) = 0;
    virtual krnl::RESULT read_dir(tb::VECTOR<u::fs::DIRENT *> *dirents_out, tb::VECTOR<char *> const &path_items) = 0;
    virtual krnl::RESULT get_volume_info(VOLUME_INFO *volume_info_out) = 0;
};

krnl::RESULT open_file(u::fs::OPENED_FILE **file_out, char const *path);
krnl::RESULT read_dir(tb::VECTOR<u::fs::DIRENT *> *dirents_out, char const *path);
krnl::RESULT get_volume_info(u::fs::VOLUME_INFO *volume_info_out, char const *path);
krnl::RESULT get_drive_letter(char *drive_letter_out, char const *path);
krnl::RESULT make_abs_path(char **abs_path_out, char const *path, char const *base_path);

} // namespace fs

} // namespace u

#endif

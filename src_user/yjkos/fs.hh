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

/** Metadata returned for a file or directory. */
struct DIRENT {
    char *file_name;             /**< Null-terminated file or directory name owned by this entry. */
    uint8_t attributes;          /**< Filesystem-specific attribute flags. */
    uint16_t creation_time;      /**< Creation time in the filesystem's encoded format. */
    uint16_t creation_date;      /**< Creation date in the filesystem's encoded format. */
    uint16_t last_accessed_date; /**< Date of the last access in the filesystem's encoded format. */
    uint16_t last_modified_time; /**< Last modification time in the filesystem's encoded format. */
    uint16_t last_modified_date; /**< Last modification date in the filesystem's encoded format. */
    uint32_t size_in_bytes;      /**< File size in bytes; directories report zero. */

    DIRENT() : file_name(NULL), attributes(0), creation_time(0), creation_date(0), last_accessed_date(0), last_modified_time(0), last_modified_date(0), size_in_bytes(0) {}

    /** Creates an entry and copies its file name.
     * @param[out] out Receives the newly allocated entry on success.
     * @param[in] file_name Null-terminated name to copy.
     * @param[in] attributes Filesystem-specific attribute flags.
     * @param[in] creation_time Encoded creation time.
     * @param[in] creation_date Encoded creation date.
     * @param[in] last_accessed_date Encoded last-access date.
     * @param[in] last_modified_time Encoded last-modification time.
     * @param[in] last_modified_date Encoded last-modification date.
     * @param[in] size_in_bytes File size in bytes.
     * @return `RESULT_OK` on success; an error if an argument is invalid or allocation fails.
     */
    static krnl::RESULT create(
        DIRENT **out,
        char const *file_name,
        uint8_t attributes,
        uint16_t creation_time,
        uint16_t creation_date,
        uint16_t last_accessed_date,
        uint16_t last_modified_time,
        uint16_t last_modified_date,
        uint32_t size_in_bytes) {
        krnl::RESULT res;
        DIRENT *dirent;
        char *file_name_copy = NULL;
        if (out == NULL || file_name == NULL) {
            res = krnl::RESULT_ERR_INVALID_ARGUMENT;
            goto out;
        }
        *out = NULL;
        file_name_copy = tb::string::strdup(file_name);
        if (file_name_copy == NULL) {
            res = krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
            goto out;
        }
        dirent = new (NOTHROW) DIRENT;
        if (dirent == NULL) {
            res = krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
            goto out;
        }
        dirent->file_name = file_name_copy;
        file_name_copy = NULL;
        dirent->attributes = attributes;
        dirent->creation_time = creation_time;
        dirent->creation_date = creation_date;
        dirent->last_accessed_date = last_accessed_date;
        dirent->last_modified_time = last_modified_time;
        dirent->last_modified_date = last_modified_date;
        dirent->size_in_bytes = size_in_bytes;
        *out = dirent;
        res = krnl::RESULT_OK;
    out:
        delete[] file_name_copy;
        return res;
    }

    ~DIRENT() {
        delete[] this->file_name;
    }
};

/** Deletes entries returned by `FS::read_dir` and empties the vector. */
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
    SEEK_BEG, /**< Offset is relative to the beginning of the file. */
    SEEK_CUR, /**< Offset is relative to the current file position. */
    SEEK_END  /**< Offset is relative to the end of the file. */
};

/** An opened file with a sequential read position. */
struct OPENED_FILE {
    virtual ~OPENED_FILE() {}
    /**
     * Reads sequentially from the current file position.
     * @param[out] buf Receives the bytes read; must hold the requested number of bytes.
     * @param[in,out] size Requested byte count on entry, actual byte count on return.
     * @return `RESULT_OK` on success, including end-of-file; an error if the read fails or arguments are invalid.
     * @note A successful read at end-of-file sets `*size` to zero. Reads stop at the end of the file.
     */
    virtual krnl::RESULT read(void *buf, long *size) = 0;
    /** Resets the file position to byte zero. */
    virtual void seek_beginning() = 0;
    /**
     * Advances the file position by a nonnegative number of bytes.
     * @param[in] size Number of bytes to advance.
     * @return `RESULT_OK` on success; an error if the cluster chain cannot be read or memory allocation fails.
     * @note The position stops at the end of the file if `size` extends past it.
     */
    virtual krnl::RESULT seek_forward(long size) = 0;
    /**
     * Returns the current file position in bytes from the beginning.
     * @return Current position, in bytes.
     */
    virtual long tell() const = 0;
    /** Returns the file size in bytes.
     * @return File size, in bytes.
     */
    virtual long file_size() const = 0;
    /**
     * Moves the file position relative to the selected origin.
     * @param[in] offset Signed byte offset from `origin`; `SEEK_END` uses offsets relative to the file end.
     * @param[in] origin Position from which to apply `offset`.
     * @note Positions before the beginning or beyond the end are clamped to the respective file boundary. This method has no return value, so it cannot report an I/O or allocation failure while moving through the cluster chain.
     */
    void seek(long offset, SEEK_ORIGIN origin);
};
/** Filesystem operations exposed to userspace. */
struct FS {
    virtual ~FS() {}
    /** Opens a file by its path components.
     * @param[out] out Receives the opened file on success; the caller owns it.
     * @param[in] path_items Ordered directory and file names identifying the file.
     * @return `RESULT_OK` on success; an error if the path cannot be resolved or allocation fails.
     */
    virtual krnl::RESULT open_file(OPENED_FILE **out, tb::VECTOR<char *> const &path_items) = 0;
    /** Reads the entries in a directory.
     * @param[out] out Receives the entries on success, replacing its previous contents. The caller owns each entry and releases them with `free_dirents`.
     * @param[in] path_items Ordered directory names identifying the directory.
     * @return `RESULT_OK` on success; an error if the path is not a directory, cannot be resolved, or allocation or I/O fails.
     */
    virtual krnl::RESULT read_dir(tb::VECTOR<u::fs::DIRENT *> *out, tb::VECTOR<char *> const &path_items) = 0;
};

krnl::RESULT open_file(u::fs::OPENED_FILE **out, char const *path);
krnl::RESULT read_dir(tb::VECTOR<u::fs::DIRENT *> *out, char const *path);

} // namespace fs

} // namespace u

#endif

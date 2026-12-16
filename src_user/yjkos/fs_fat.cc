/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "fs_fat.hh"
#include "disk.hh"
#include "fs.hh"
#include <kernel/result.hh>
#include <new.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.hh>
#include <toolbox/base.hh>
#include <toolbox/bitmap.hh>
#include <toolbox/memory.hh>
#include <vector.hh>

/* https://wiki.osdev.org/FAT#BPB_(BIOS_Parameter_Block) */
struct BPB {
    uint8_t jump_bytes[3];
    uint8_t oem_id[8];
    uint16_t bytes_per_sector;
    uint8_t sectors_per_cluster;
    uint16_t reserved_sectors;
    uint8_t fat_count;
    uint16_t root_ent_count;
    uint16_t total_sectors16;
    uint8_t media_desc;
    uint16_t sectors_per_fat;   /* FAT12/FAT16 only */
    uint16_t sectors_per_track; /* Don't use if possible */
    uint16_t head_count;        /* Don't use if possible */
    uint32_t hidden_sectors;
    uint32_t total_sectors32;
} __attribute__((packed));

/******************************************************************************/

/* https://wiki.osdev.org/FAT#FAT_12_and_FAT_16 */
struct EBPB_FAT16 {
    uint8_t drive_num; /* Don't use if possible */
    uint8_t reserved;
    uint8_t signature; /* Must be 0x28 or 0x29 */
    uint32_t volume_serial;
    uint8_t volume_label[11];
    uint8_t system_id_str[8];
    uint8_t boot_code[448];
    uint16_t boot_signature; /* 0xAA55 */
} __attribute__((packed));

struct FAT16_HEADER {
    BPB bpb;
    EBPB_FAT16 ebpb;
} __attribute__((packed));

/******************************************************************************/

struct FAT16_DIRENT {
    char file_name[11];
    uint8_t attrs;
    uint8_t reserved0;
    uint8_t creation_time_tenths;
    uint16_t creation_time;
    uint16_t creation_date;
    uint16_t last_accessed_date;
    uint16_t cluster_num_hi; /* FAT32 only */
    uint16_t last_modified_time;
    uint16_t last_modified_date;
    uint16_t cluster_num_lo;
    uint32_t size_bytes;
} __attribute__((packed));
static bool dirent_name_matches(FAT16_DIRENT const &dirent, char const *path_item) {
    char short_name[11];
    for (size_t i = 0; i < sizeof(short_name); i++) {
        short_name[i] = ' ';
    }
    size_t base_len = 0;
    size_t ext_len = 0;
    bool in_ext = false;
    for (size_t i = 0; path_item[i] != '\0'; i++) {
        char c = path_item[i];
        if (c == '.') {
            if (in_ext) {
                return false;
            }
            in_ext = true;
            continue;
        }
        if ('a' <= c && c <= 'z') {
            c -= 'a' - 'A';
        }
        if (in_ext) {
            if (ext_len == 3) {
                return false;
            }
            short_name[8 + ext_len] = c;
            ext_len++;
        } else {
            if (base_len == 8) {
                return false;
            }
            short_name[base_len] = c;
            base_len++;
        }
    }
    if (base_len == 0) {
        return false;
    }
    for (size_t i = 0; i < sizeof(short_name); i++) {
        if (dirent.file_name[i] != short_name[i]) {
            return false;
        }
    }
    return true;
}
static void format_short_name(char *short_name_out, char const *name) {
    size_t name_len = 8;
    while (name_len > 0 && name[name_len - 1] == ' ') {
        name_len--;
    }
    size_t ext_len = 3;
    while (ext_len > 0 && name[8 + ext_len - 1] == ' ') {
        ext_len--;
    }
    size_t out_len = 0;
    for (size_t i = 0; i < name_len; i++) {
        short_name_out[out_len++] = name[i];
    }
    if (ext_len > 0) {
        short_name_out[out_len++] = '.';
        for (size_t i = 0; i < ext_len; i++) {
            short_name_out[out_len++] = name[8 + i];
        }
    }
    short_name_out[out_len] = '\0';
}
static u::fs::DATE_TIME decode_fat_date_time(uint16_t date, uint16_t time) {
    u::fs::DATE_TIME value;
    uint16_t year = 1980 + ((date >> 9) & 0x7f);
    uint8_t month = (uint8_t)((date >> 5) & 0x0f);
    uint8_t day = (uint8_t)(date & 0x1f);
    uint8_t hour = (uint8_t)((time >> 11) & 0x1f);
    uint8_t minute = (uint8_t)((time >> 5) & 0x3f);
    uint8_t second = (uint8_t)((time & 0x1f) * 2);
    if (date == 0 || month == 0 || month > 12 || day == 0 || day > 31 || hour > 23 || minute > 59 || second > 59) {
        return value;
    }
    value.year = year;
    value.month = month;
    value.day = day;
    value.hour = hour;
    value.minute = minute;
    value.second = second;
    value.valid = true;
    return value;
}

struct FAT_FS : u::fs::FS {
    FAT16_HEADER header;
    u::disk::PARTITION &partition;
    uint32_t total_sectors;
    uint32_t root_dir_sector;
    uint32_t root_dir_sectors;
    uint32_t first_data_sector;
    uint32_t cluster_count;
    uint16_t *fat_sector_buf;

    FAT_FS(u::disk::PARTITION &partition)
        : partition(partition), total_sectors(0), root_dir_sector(0), root_dir_sectors(0), first_data_sector(0), cluster_count(0), fat_sector_buf(NULL) {}
    ~FAT_FS() {
        delete[] this->fat_sector_buf;
    }
    krnl::RESULT open_file(u::fs::OPENED_FILE **file_out, tb::VECTOR<char *> const &path_items);
    krnl::RESULT read_dir(tb::VECTOR<u::fs::DIRENT *> *dirents_out, tb::VECTOR<char *> const &path_items);
    krnl::RESULT get_volume_info(u::fs::VOLUME_INFO *volume_info_out);
};
static krnl::RESULT read_root_dir(FAT_FS &fs, tb::VECTOR<FAT16_DIRENT> *dirents_out) {
    krnl::RESULT res;
    long entries_per_sector = fs.header.bpb.bytes_per_sector / sizeof(FAT16_DIRENT);
    long allocated_entries = fs.root_dir_sectors * entries_per_sector;
    FAT16_DIRENT *dirent_buf = NULL;
    dirent_buf = new (NOTHROW) FAT16_DIRENT[allocated_entries];
    if (dirent_buf == NULL) {
        res = krnl::RESULT_ERR_NOT_ENOUGH_MEM;
        goto out;
    }
    res = fs.partition.read_exact(dirent_buf, fs.root_dir_sector, fs.root_dir_sectors);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    {
        tb::VECTOR<FAT16_DIRENT> entries(dirent_buf, fs.header.bpb.root_ent_count);
        entries.move_to(dirents_out);
        dirent_buf = NULL;
    }
out:
    delete[] dirent_buf;
    return res;
}
static long bytes_per_cluster(FAT_FS &fs) {
    return fs.header.bpb.sectors_per_cluster * fs.header.bpb.bytes_per_sector;
}
static bool is_valid_cluster(FAT_FS &fs, long cluster) {
    return cluster >= 2 && (uint32_t)(cluster - 2) < fs.cluster_count;
}
static void fat_offset_for_cluster(u::disk::LBA *lba_out, long *offset_out, FAT_FS &fs, long cluster) {
    u::disk::LBA first_fat_lba = fs.header.bpb.reserved_sectors;
    long sector_size = fs.header.bpb.bytes_per_sector;
    long fat_offset = cluster * 2;
    u::disk::LBA fat_lba = first_fat_lba + (fat_offset / sector_size);
    long ent_offset = fat_offset % sector_size;
    *lba_out = fat_lba;
    *offset_out = ent_offset;
}
static krnl::RESULT next_cluster(long *cluster_out, FAT_FS &fs, long cluster) {
    if (cluster_out == NULL || !is_valid_cluster(fs, cluster)) {
        return krnl::RESULT_ERR_IO;
    }
    u::disk::LBA cluster_lba = fs.first_data_sector + ((cluster - 2) * fs.header.bpb.sectors_per_cluster);
    if (cluster_lba + fs.header.bpb.sectors_per_cluster > fs.total_sectors || cluster_lba + fs.header.bpb.sectors_per_cluster > fs.partition.block_count) {
        return krnl::RESULT_ERR_IO;
    }
    u::disk::LBA fat_lba;
    long fat_offset;
    fat_offset_for_cluster(&fat_lba, &fat_offset, fs, cluster);
    if (fat_lba >= fs.header.bpb.reserved_sectors + fs.header.bpb.sectors_per_fat) {
        return krnl::RESULT_ERR_IO;
    }
    if (fs.fat_sector_buf == NULL) {
        fs.fat_sector_buf = new (NOTHROW) uint16_t[fs.header.bpb.bytes_per_sector / sizeof(uint16_t)];
        if (fs.fat_sector_buf == NULL) {
            return krnl::RESULT_ERR_NOT_ENOUGH_MEM;
        }
    }
    krnl::RESULT res = fs.partition.read_exact(fs.fat_sector_buf, fat_lba, 1);
    if (res != krnl::RESULT_OK) {
        return res;
    }
    uint16_t next_cluster_value = fs.fat_sector_buf[fat_offset / sizeof(uint16_t)];
    if (next_cluster_value == 0xfff7 || next_cluster_value == 0 || next_cluster_value == 1 || (0xfff0 <= next_cluster_value && next_cluster_value <= 0xfff6) || (next_cluster_value < 0xfff0 && !is_valid_cluster(fs, next_cluster_value))) {
        /* Bad, free, reserved, or out-of-range next cluster. */
        return krnl::RESULT_ERR_IO;
    } else if (0xfff8 <= next_cluster_value) {
        *cluster_out = 0;
    } else {
        *cluster_out = next_cluster_value;
    }
    return krnl::RESULT_OK;
}
/* Next cluster number is written back through `cluster_in_out`, or 0 if none found. */
static krnl::RESULT read_cluster_and_advance(FAT_FS &fs, void *buf, long *cluster_in_out) {
    if (buf == NULL || cluster_in_out == NULL || !is_valid_cluster(fs, *cluster_in_out)) {
        return krnl::RESULT_ERR_IO;
    }
    long cluster_in = *cluster_in_out;
    u::disk::LBA cluster_lba = fs.first_data_sector + ((cluster_in - 2) * fs.header.bpb.sectors_per_cluster);
    if (cluster_lba + fs.header.bpb.sectors_per_cluster > fs.total_sectors || cluster_lba + fs.header.bpb.sectors_per_cluster > fs.partition.block_count) {
        return krnl::RESULT_ERR_IO;
    }
    krnl::RESULT res = fs.partition.read_exact(buf, cluster_lba, fs.header.bpb.sectors_per_cluster);
    if (res != krnl::RESULT_OK) {
        return res;
    }
    res = next_cluster(cluster_in_out, fs, cluster_in);
    if (res != krnl::RESULT_OK) {
        return res;
    }
    return krnl::RESULT_OK;
}
static krnl::RESULT read_dir(FAT_FS &fs, tb::VECTOR<FAT16_DIRENT> *dirents_out, FAT16_DIRENT const &dirent) {
    krnl::RESULT res;
    tb::VECTOR<FAT16_DIRENT> entries;
    long cluster = dirent.cluster_num_lo; /* TODO: Also read cluster_num_hi in FAT32 */
    long dirents_per_cluster = bytes_per_cluster(fs) / sizeof(FAT16_DIRENT);
    FAT16_DIRENT *dirent_buf = NULL;
    tb::BITMAP visited_clusters = {NULL, 0};
    if (!is_valid_cluster(fs, cluster) || dirents_per_cluster == 0) {
        res = krnl::RESULT_ERR_IO;
        goto out;
    }
    dirent_buf = new (NOTHROW) FAT16_DIRENT[dirents_per_cluster];
    if (dirent_buf == NULL) {
        res = krnl::RESULT_ERR_NOT_ENOUGH_MEM;
        goto out;
    }
    visited_clusters.words_len = tb::BITMAP::needed_word_count((long)fs.cluster_count);
    visited_clusters.words = new (NOTHROW) tb::BITMAP_WORD[visited_clusters.words_len];
    if (visited_clusters.words == NULL) {
        res = krnl::RESULT_ERR_NOT_ENOUGH_MEM;
        goto out;
    }
    for (long i = 0; i < visited_clusters.words_len; i++) {
        visited_clusters.words[i] = 0;
    }
    while (cluster != 0) {
        uint32_t cluster_idx = (uint32_t)(cluster - 2);
        if (visited_clusters.is_bit_set(cluster_idx)) {
            res = krnl::RESULT_ERR_IO;
            goto out;
        }
        visited_clusters.set_bit(cluster_idx);
        res = read_cluster_and_advance(fs, dirent_buf, &cluster);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        for (long i = 0; i < dirents_per_cluster; i++) {
            res = entries.push(&dirent_buf[i]);
            if (res != krnl::RESULT_OK) {
                goto out;
            }
        }
    }
    entries.move_to(dirents_out);
    res = krnl::RESULT_OK;
out:
    delete[] dirent_buf;
    delete[] visited_clusters.words;
    return res;
}
static krnl::RESULT locate_dirent(FAT16_DIRENT *dirent_out, FAT_FS &fs, tb::VECTOR<char *> const &path_items) {
    tb_assert(path_items.len() != 0);
    tb::VECTOR<FAT16_DIRENT> current_dirents;
    krnl::RESULT res = read_root_dir(fs, &current_dirents);
    if (res != krnl::RESULT_OK) {
        return res;
    }
    for (long i = 0; i < path_items.len(); i++) {
        FAT16_DIRENT dirent;
        bool found = false;
        for (long j = 0; j < current_dirents.len(); j++) {
            if (dirent_name_matches(current_dirents[j], path_items[i])) {
                dirent = current_dirents[j];
                found = true;
                break;
            }
        }
        if (!found) {
            /* File not found */
            return krnl::RESULT_ERR_IO;
        }
        if (i != path_items.len() - 1) {
            /* Load next directory */
            res = read_dir(fs, &current_dirents, dirent);
            if (res != krnl::RESULT_OK) {
                return res;
            }
        } else {
            *dirent_out = dirent;
        }
    }
    return krnl::RESULT_OK;
}

struct OPENED_FILE : u::fs::OPENED_FILE {
    FAT_FS &fs;
    FAT16_DIRENT dirent;
    long cluster;
    long last_cluster;
    long next_cluster;
    long offset_in_cluster;
    uint32_t file_offset;
    uint8_t *cluster_buf;
    tb::BITMAP visited_clusters;

    OPENED_FILE(FAT_FS &fs, FAT16_DIRENT const &dirent)
        : fs(fs), dirent(dirent), cluster(dirent.cluster_num_lo), last_cluster(-1),
          offset_in_cluster(0), file_offset(0), cluster_buf(NULL), visited_clusters() {}
    ~OPENED_FILE() {
        delete[] this->cluster_buf;
        delete[] this->visited_clusters.words;
    }
    krnl::RESULT read(void *buf, long *byte_count_in_out);
    void seek_beginning();
    krnl::RESULT seek_forward(long size);
    long tell() const;
    long file_size() const;
};
krnl::RESULT OPENED_FILE::read(void *buf, long *byte_count_in_out) {
    if (byte_count_in_out == NULL) {
        return krnl::RESULT_ERR_INVALID_ARG;
    }
    long requested_size = *byte_count_in_out;
    *byte_count_in_out = 0;
    if (requested_size < 0 || (requested_size > 0 && buf == NULL)) {
        return krnl::RESULT_ERR_INVALID_ARG;
    }

    if (requested_size == 0 || this->file_offset >= this->dirent.size_bytes) {
        return krnl::RESULT_OK;
    }
    uint32_t remaining_file_size = this->dirent.size_bytes - this->file_offset;
    long read_limit = requested_size;
    if ((uint32_t)read_limit > remaining_file_size) {
        read_limit = (long)remaining_file_size;
    }

    long bytes_per_cluster = this->fs.header.bpb.sectors_per_cluster * this->fs.header.bpb.bytes_per_sector;

    long read_size = 0;
    uint8_t *dest = static_cast<uint8_t *>(buf);
    while (read_size < read_limit) {
        if (this->last_cluster != this->cluster) {
            if (!is_valid_cluster(this->fs, this->cluster)) {
                *byte_count_in_out = read_size;
                return krnl::RESULT_ERR_IO;
            }
            if (this->visited_clusters.words == NULL) {
                this->visited_clusters.words_len = tb::BITMAP::needed_word_count((long)this->fs.cluster_count);
                this->visited_clusters.words = new (NOTHROW) tb::BITMAP_WORD[this->visited_clusters.words_len];
                if (this->visited_clusters.words == NULL) {
                    this->visited_clusters.words_len = 0;
                    *byte_count_in_out = read_size;
                    return krnl::RESULT_ERR_NOT_ENOUGH_MEM;
                }
                for (long i = 0; i < this->visited_clusters.words_len; i++) {
                    this->visited_clusters.words[i] = 0;
                }
            }
            uint32_t cluster_idx = (uint32_t)(this->cluster - 2);
            if (this->visited_clusters.is_bit_set(cluster_idx)) {
                *byte_count_in_out = read_size;
                return krnl::RESULT_ERR_IO;
            }
            if (this->cluster_buf == NULL) {
                this->cluster_buf = new (NOTHROW) uint8_t[bytes_per_cluster];
                if (this->cluster_buf == NULL) {
                    *byte_count_in_out = read_size;
                    return krnl::RESULT_ERR_NOT_ENOUGH_MEM;
                }
            }
            long cluster = this->cluster;
            krnl::RESULT res = read_cluster_and_advance(this->fs, this->cluster_buf, &cluster);
            if (res != krnl::RESULT_OK) {
                *byte_count_in_out = read_size;
                return res;
            }
            this->visited_clusters.set_bit(cluster_idx);
            this->last_cluster = this->cluster;
            this->next_cluster = cluster;
        }
        long remaining_cluster_bytes = bytes_per_cluster - this->offset_in_cluster;
        long remaining_bytes = read_limit - read_size;
        long bytes_to_read = remaining_bytes < remaining_cluster_bytes ? remaining_bytes : remaining_cluster_bytes;
        tb::memory::copy(dest, &this->cluster_buf[this->offset_in_cluster], bytes_to_read);
        read_size += bytes_to_read;
        this->file_offset += (uint32_t)bytes_to_read;
        *byte_count_in_out = read_size;
        dest += bytes_to_read;
        this->offset_in_cluster += bytes_to_read;
        if (this->offset_in_cluster == bytes_per_cluster) {
            this->cluster = this->next_cluster;
            this->last_cluster = -1;
            this->offset_in_cluster = 0;
        }
    }
    return krnl::RESULT_OK;
}
void OPENED_FILE::seek_beginning() {
    this->cluster = this->dirent.cluster_num_lo;
    this->last_cluster = -1;
    this->offset_in_cluster = 0;
    this->file_offset = 0;
    if (this->visited_clusters.words != NULL) {
        for (long i = 0; i < this->visited_clusters.words_len; i++) {
            this->visited_clusters.words[i] = 0;
        }
    }
}
krnl::RESULT OPENED_FILE::seek_forward(long size) {
    long requested_size = size;
    if (requested_size < 0) {
        return krnl::RESULT_ERR_INVALID_ARG;
    }

    if (requested_size == 0 || this->file_offset >= this->dirent.size_bytes) {
        return krnl::RESULT_OK;
    }
    uint32_t remaining_file_size = this->dirent.size_bytes - this->file_offset;
    long read_limit = requested_size;
    if ((uint32_t)read_limit > remaining_file_size) {
        read_limit = (long)remaining_file_size;
    }

    long bytes_per_cluster = this->fs.header.bpb.sectors_per_cluster * this->fs.header.bpb.bytes_per_sector;
    long read_size = 0;
    while (read_size < read_limit) {
        if (this->last_cluster != this->cluster) {
            if (!is_valid_cluster(this->fs, this->cluster)) {
                return krnl::RESULT_ERR_IO;
            }
            if (this->visited_clusters.words == NULL) {
                this->visited_clusters.words_len = tb::BITMAP::needed_word_count((long)this->fs.cluster_count);
                this->visited_clusters.words = new (NOTHROW) tb::BITMAP_WORD[this->visited_clusters.words_len];
                if (this->visited_clusters.words == NULL) {
                    this->visited_clusters.words_len = 0;
                    return krnl::RESULT_ERR_NOT_ENOUGH_MEM;
                }
                for (long i = 0; i < this->visited_clusters.words_len; i++) {
                    this->visited_clusters.words[i] = 0;
                }
            }
            uint32_t cluster_idx = (uint32_t)(this->cluster - 2);
            if (this->visited_clusters.is_bit_set(cluster_idx)) {
                return krnl::RESULT_ERR_IO;
            }
            if (this->cluster_buf == NULL) {
                this->cluster_buf = new (NOTHROW) uint8_t[bytes_per_cluster];
                if (this->cluster_buf == NULL) {
                    return krnl::RESULT_ERR_NOT_ENOUGH_MEM;
                }
            }
            long cluster = this->cluster;
            krnl::RESULT res = read_cluster_and_advance(this->fs, this->cluster_buf, &cluster);
            if (res != krnl::RESULT_OK) {
                return res;
            }
            this->visited_clusters.set_bit(cluster_idx);
            this->last_cluster = this->cluster;
            this->next_cluster = cluster;
        }
        long remaining_cluster_bytes = bytes_per_cluster - this->offset_in_cluster;
        long remaining_bytes = read_limit - read_size;
        long bytes_to_read = remaining_bytes < remaining_cluster_bytes ? remaining_bytes : remaining_cluster_bytes;
        read_size += bytes_to_read;
        this->file_offset += (uint32_t)bytes_to_read;
        this->offset_in_cluster += bytes_to_read;
        if (this->offset_in_cluster == bytes_per_cluster) {
            this->cluster = this->next_cluster;
            this->last_cluster = -1;
            this->offset_in_cluster = 0;
        }
    }
    if (this->visited_clusters.words != NULL) {
        for (long i = 0; i < this->visited_clusters.words_len; i++) {
            this->visited_clusters.words[i] = 0;
        }
    }
    return krnl::RESULT_OK;
}
long OPENED_FILE::tell() const {
    return this->file_offset;
}
long OPENED_FILE::file_size() const {
    return this->dirent.size_bytes;
}
krnl::RESULT FAT_FS::open_file(u::fs::OPENED_FILE **file_out, tb::VECTOR<char *> const &path_items) {
    if (file_out == NULL) {
        return krnl::RESULT_ERR_INVALID_ARG;
    }
    *file_out = NULL;
    FAT16_DIRENT dirent;
    krnl::RESULT res = locate_dirent(&dirent, *this, path_items);
    if (res != krnl::RESULT_OK) {
        return res;
    }
    *file_out = new (NOTHROW) OPENED_FILE(*this, dirent);
    if (*file_out == NULL) {
        return krnl::RESULT_ERR_NOT_ENOUGH_MEM;
    }
    return krnl::RESULT_OK;
}
krnl::RESULT FAT_FS::read_dir(tb::VECTOR<u::fs::DIRENT *> *dirents_out, tb::VECTOR<char *> const &path_items) {
    krnl::RESULT res;
    FAT16_DIRENT dirent;
    tb::VECTOR<FAT16_DIRENT> dirents;
    tb::VECTOR<u::fs::DIRENT *> res_dirents;
    u::fs::DIRENT *entry = NULL;
    if (dirents_out == NULL) {
        res = krnl::RESULT_ERR_INVALID_ARG;
        goto out;
    }
    if (path_items.len() != 0) {
        res = locate_dirent(&dirent, *this, path_items);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        if ((dirent.attrs & 0x10) == 0) {
            res = krnl::RESULT_ERR_INVALID_ARG;
            goto out;
        }
        res = ::read_dir(*this, &dirents, dirent);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
    } else {
        res = ::read_root_dir(*this, &dirents);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
    }
    for (long i = 0; i < dirents.len(); i++) {
        FAT16_DIRENT const &raw_dirent = dirents[i];
        if ((uint8_t)raw_dirent.file_name[0] == 0x00) {
            break;
        }
        if ((uint8_t)raw_dirent.file_name[0] == 0xe5 || raw_dirent.attrs == 0x0f || (raw_dirent.attrs & 0x08) != 0) {
            continue;
        }
        char name[13];
        format_short_name(name, raw_dirent.file_name);
        if (name[0] == '.' && (name[1] == '\0' || (name[1] == '.' && name[2] == '\0'))) {
            continue;
        }
        res = u::fs::DIRENT::create(
            &entry,
            name,
            raw_dirent.attrs,
            (raw_dirent.attrs & 0x10) != 0,
            raw_dirent.creation_time,
            raw_dirent.creation_date,
            raw_dirent.last_accessed_date,
            raw_dirent.last_modified_time,
            raw_dirent.last_modified_date,
            decode_fat_date_time(raw_dirent.last_modified_date, raw_dirent.last_modified_time),
            raw_dirent.size_bytes);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        res = res_dirents.push(&entry);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        entry = NULL;
    }
    u::fs::free_dirents(dirents_out);
    res_dirents.move_to(dirents_out);
    res = krnl::RESULT_OK;
out:
    delete entry;
    u::fs::free_dirents(&res_dirents);
    return res;
}
krnl::RESULT FAT_FS::get_volume_info(u::fs::VOLUME_INFO *volume_info_out) {
    krnl::RESULT res;
    u::fs::VOLUME_INFO volume_info;
    tb::VECTOR<FAT16_DIRENT> root_dirents;
    uint16_t *fat_sector = NULL;
    if (volume_info_out == NULL) {
        res = krnl::RESULT_ERR_INVALID_ARG;
        goto out;
    }

    fat_sector = new (NOTHROW) uint16_t[this->header.bpb.bytes_per_sector / sizeof(uint16_t)];
    if (fat_sector == NULL) {
        res = krnl::RESULT_ERR_NOT_ENOUGH_MEM;
        goto out;
    }

    {
        uint32_t free_cluster_count = 0;
        uint32_t entries_per_sector = this->header.bpb.bytes_per_sector / sizeof(uint16_t);
        for (uint32_t sector_idx = 0; sector_idx < this->header.bpb.sectors_per_fat; sector_idx++) {
            u::disk::LBA fat_lba = this->header.bpb.reserved_sectors + sector_idx;
            res = this->partition.read_exact(fat_sector, fat_lba, 1);
            if (res != krnl::RESULT_OK) {
                goto out;
            }
            for (uint32_t entry_idx = 0; entry_idx < entries_per_sector; entry_idx++) {
                uint32_t cluster = sector_idx * entries_per_sector + entry_idx;
                if (cluster < 2) {
                    continue;
                }
                if (cluster >= this->cluster_count + 2) {
                    break;
                }
                if (fat_sector[entry_idx] == 0) {
                    free_cluster_count++;
                }
            }
        }
        uint64_t bytes_per_cluster = (uint64_t)this->header.bpb.sectors_per_cluster * this->header.bpb.bytes_per_sector;
        volume_info.total_bytes = (uint64_t)this->total_sectors * this->header.bpb.bytes_per_sector;
        volume_info.free_bytes = (uint64_t)free_cluster_count * bytes_per_cluster;
    }

    res = ::read_root_dir(*this, &root_dirents);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    for (long i = 0; i < root_dirents.len(); i++) {
        FAT16_DIRENT const &dirent = root_dirents[i];
        if ((uint8_t)dirent.file_name[0] == 0x00) {
            break;
        }
        if ((uint8_t)dirent.file_name[0] == 0xe5 || dirent.attrs == 0x0f || (dirent.attrs & 0x08) == 0) {
            continue;
        }
        for (size_t j = 0; j < 11; j++) {
            volume_info.label[j] = dirent.file_name[j];
        }
        volume_info.label[11] = '\0';
        break;
    }
    if (volume_info.label[0] == '\0') {
        for (size_t i = 0; i < 11; i++) {
            volume_info.label[i] = (char)this->header.ebpb.volume_label[i];
        }
        volume_info.label[11] = '\0';
    }
    {
        size_t label_len = 11;
        while (label_len > 0 && volume_info.label[label_len - 1] == ' ') {
            volume_info.label[--label_len] = '\0';
        }
        if (label_len == 7 && volume_info.label[0] == 'N' && volume_info.label[1] == 'O' && volume_info.label[2] == ' ' && volume_info.label[3] == 'N' && volume_info.label[4] == 'A' && volume_info.label[5] == 'M' && volume_info.label[6] == 'E') {
            volume_info.label[0] = '\0';
        }
    }
    volume_info.serial_num = this->header.ebpb.volume_serial;
    *volume_info_out = volume_info;
    res = krnl::RESULT_OK;
out:
    delete[] fat_sector;
    return res;
}

static bool is_power_of_two(uint32_t value) {
    return value != 0 && (value & (value - 1)) == 0;
}

static krnl::RESULT validate_volume(FAT_FS &fs) {
    BPB const &bpb = fs.header.bpb;
    if (fs.header.ebpb.boot_signature != 0xaa55 || bpb.bytes_per_sector != fs.partition.disk->block_size || bpb.bytes_per_sector < sizeof(FAT16_DIRENT) || bpb.bytes_per_sector % sizeof(FAT16_DIRENT) != 0 || !is_power_of_two(bpb.sectors_per_cluster) || bpb.sectors_per_cluster > 128 || bpb.reserved_sectors == 0 || bpb.fat_count == 0 || bpb.sectors_per_fat == 0 || bpb.root_ent_count == 0) {
        return krnl::RESULT_ERR_INVALID_ARG;
    }

    uint32_t total_sectors = bpb.total_sectors16 != 0 ? bpb.total_sectors16 : bpb.total_sectors32;
    if (total_sectors == 0 || total_sectors > fs.partition.block_count) {
        return krnl::RESULT_ERR_INVALID_ARG;
    }

    uint64_t root_dir_bytes = (uint64_t)bpb.root_ent_count * sizeof(FAT16_DIRENT);
    uint64_t root_dir_sectors = (root_dir_bytes + bpb.bytes_per_sector - 1) / bpb.bytes_per_sector;
    uint64_t root_dir_sector = bpb.reserved_sectors + (uint64_t)bpb.fat_count * bpb.sectors_per_fat;
    uint64_t first_data_sector = root_dir_sector + root_dir_sectors;
    if (first_data_sector >= total_sectors || first_data_sector > 0xffffffffu || root_dir_sector > 0xffffffffu || root_dir_sectors > 0xffffffffu) {
        return krnl::RESULT_ERR_INVALID_ARG;
    }

    uint32_t cluster_count = (total_sectors - (uint32_t)first_data_sector) / bpb.sectors_per_cluster;
    uint64_t fat_entry_count = (uint64_t)bpb.sectors_per_fat * bpb.bytes_per_sector / sizeof(uint16_t);
    if (cluster_count < 4085 || cluster_count > 65524 || fat_entry_count < (uint64_t)cluster_count + 2) {
        return krnl::RESULT_ERR_INVALID_ARG;
    }

    fs.total_sectors = total_sectors;
    fs.root_dir_sector = (uint32_t)root_dir_sector;
    fs.root_dir_sectors = (uint32_t)root_dir_sectors;
    fs.first_data_sector = (uint32_t)first_data_sector;
    fs.cluster_count = cluster_count;
    return krnl::RESULT_OK;
}

krnl::RESULT u::fat::mount(u::fs::FS **fs_out, u::disk::PARTITION &partition) {
    krnl::RESULT res;
    FAT_FS *fs = NULL;
    if (fs_out == NULL) {
        res = krnl::RESULT_ERR_INVALID_ARG;
        goto out;
    }
    *fs_out = NULL;
    if (partition.disk == NULL || partition.disk->block_size != sizeof(FAT16_HEADER) || partition.block_count == 0) {
        res = krnl::RESULT_ERR_INVALID_ARG;
        goto out;
    }
    fs = new (NOTHROW) FAT_FS(partition);
    if (fs == NULL) {
        res = krnl::RESULT_ERR_NOT_ENOUGH_MEM;
        goto out;
    }
    res = partition.read_exact(&fs->header, 0, 1);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    res = validate_volume(*fs);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    *fs_out = fs;
    fs = NULL;
    res = krnl::RESULT_OK;
out:
    delete fs;
    return res;
}

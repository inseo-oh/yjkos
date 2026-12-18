// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include "fs_fat.h"
#include "disk.h"
#include "fs.h"
#include <kernel/result.h>
#include <toolbox/heap.h>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.h>
#include <toolbox/base.h>
#include <toolbox/bitmap.h>
#include <string.h>
#include <toolbox/heap.h>
#include <vector.h>

// https://wiki.osdev.org/FAT#BPB_(BIOS_Parameter_Block)
typedef struct BPB {
    uint8_t jump_bytes[3];
    uint8_t oem_id[8];
    uint16_t bytes_per_sector;
    uint8_t sectors_per_cluster;
    uint16_t reserved_sectors;
    uint8_t fat_count;
    uint16_t root_ent_count;
    uint16_t total_sectors16;
    uint8_t media_desc;
    uint16_t sectors_per_fat;   // FAT12/FAT16 only
    uint16_t sectors_per_track; // Don't use if possible
    uint16_t head_count;
        // Don't use if possible
    uint32_t hidden_sectors;
    uint32_t total_sectors32;
} __attribute__((packed)) BPB;

//==========================================================================*===

// https://wiki.osdev.org/FAT#FAT_12_and_FAT_16
typedef struct EBPB_FAT16 {
    uint8_t drive_num; // Don't use if possible
    uint8_t reserved;
    uint8_t signature; // Must be 0x28 or 0x29
    uint32_t volume_serial;
    uint8_t volume_label[11];
    uint8_t system_id_str[8];
    uint8_t boot_code[448];
    uint16_t boot_signature; // 0xAA55
} __attribute__((packed)) EBPB_FAT16;

typedef struct FAT16_HEADER {
    BPB bpb;
    EBPB_FAT16 ebpb;
} __attribute__((packed)) FAT16_HEADER;

//==========================================================================*===

typedef struct FAT16_DIRENT {
    char file_name[11];
    uint8_t attrs;
    uint8_t reserved0;
    uint8_t creation_time_tenths;
    uint16_t creation_time;
    uint16_t creation_date;
    uint16_t last_accessed_date;
    uint16_t cluster_num_hi; // FAT32 only
    uint16_t last_modified_time;
    uint16_t last_modified_date;
    uint16_t cluster_num_lo;
    uint32_t size_bytes;
} __attribute__((packed)) FAT16_DIRENT;
typedef VECTOR(FAT16_DIRENT) FAT16_DIRENT_VECTOR;
static bool dirent_name_matches(FAT16_DIRENT const *dirent, char const *path_item) {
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
        if (dirent->file_name[i] != short_name[i]) {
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
static FS_DATE_TIME decode_fat_date_time(uint16_t date, uint16_t time) {
    FS_DATE_TIME value;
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

typedef struct FAT_FS {
    FS base;
    FAT16_HEADER header;
    DISK_PARTITION partition;
    uint32_t total_sectors;
    uint32_t root_dir_sector;
    uint32_t root_dir_sectors;
    uint32_t first_data_sector;
    uint32_t cluster_count;
    uint16_t *fat_sector_buf;

} FAT_FS;

static RESULT fat_fs_open_file(FAT_FS *self, FS_OPENED_FILE **file_out, FS_PATH_ITEMS const *path_items);
static RESULT fat_fs_read_dir(FAT_FS *self, FS_DIRENT_VECTOR *dirents_out, FS_PATH_ITEMS const *path_items);
static RESULT fat_fs_get_volume_info(FAT_FS *self, FS_VOLUME_INFO *volume_info_out);
static void fat_fs_destroy(FS *base);
static RESULT fat_fs_open_file_vtable(FS *base, FS_OPENED_FILE **file_out, FS_PATH_ITEMS const *path_items);
static RESULT fat_fs_read_dir_vtable(FS *base, void *dirents_out, FS_PATH_ITEMS const *path_items);
static RESULT fat_fs_get_volume_info_vtable(FS *base, FS_VOLUME_INFO *volume_info_out);

static RESULT fat_fs_open_file_vtable(FS *base, FS_OPENED_FILE **file_out, FS_PATH_ITEMS const *path_items) {
    return fat_fs_open_file((FAT_FS *)base, file_out, path_items);
}

static RESULT fat_fs_read_dir_vtable(FS *base, void *dirents_out, FS_PATH_ITEMS const *path_items) {
    return fat_fs_read_dir((FAT_FS *)base, (FS_DIRENT_VECTOR *)dirents_out, path_items);
}

static RESULT fat_fs_get_volume_info_vtable(FS *base, FS_VOLUME_INFO *volume_info_out) {
    return fat_fs_get_volume_info((FAT_FS *)base, volume_info_out);
}

static void fat_fs_destroy(FS *base) {
    FAT_FS *self = (FAT_FS *)base;
    heap_free(self->fat_sector_buf);
    heap_free(self);
}

static FS_VTABLE const s_fat_fs_vtable = {
    .open_file = fat_fs_open_file_vtable,
    .read_dir = fat_fs_read_dir_vtable,
    .get_volume_info = fat_fs_get_volume_info_vtable,
    .destroy = fat_fs_destroy,
};
static RESULT read_root_dir(FAT_FS *fs, FAT16_DIRENT_VECTOR *dirents_out) {
    RESULT res;
    long entries_per_sector = fs->header.bpb.bytes_per_sector / sizeof(FAT16_DIRENT);
    long allocated_entries = fs->root_dir_sectors * entries_per_sector;
    FAT16_DIRENT *dirent_buf = NULL;
    dirent_buf = (FAT16_DIRENT *)heap_malloc(sizeof(FAT16_DIRENT) * (size_t)allocated_entries);
    if (dirent_buf == NULL) {
        res = RESULT_ERR_NOT_ENOUGH_MEM;
        goto out;
    }
    res = disk_partition_read_exact(&(fs->partition), dirent_buf, fs->root_dir_sector, fs->root_dir_sectors);
    if (res != RESULT_OK) {
        goto out;
    }
    {
        FAT16_DIRENT_VECTOR entries = {.data = (dirent_buf), .len = (fs->header.bpb.root_ent_count), .capacity = (fs->header.bpb.root_ent_count)};
        vector_move_to(&(entries), dirents_out);
        dirent_buf = NULL;
    }
out:
    heap_free(dirent_buf);
    return res;
}
static long bytes_per_cluster(FAT_FS *fs) {
    return fs->header.bpb.sectors_per_cluster * fs->header.bpb.bytes_per_sector;
}
static bool is_valid_cluster(FAT_FS *fs, long cluster) {
    return cluster >= 2 && (uint32_t)(cluster - 2) < fs->cluster_count;
}
static void fat_offset_for_cluster(DISK_LBA *lba_out, long *offset_out, FAT_FS *fs, long cluster) {
    DISK_LBA first_fat_lba = fs->header.bpb.reserved_sectors;
    long sector_size = fs->header.bpb.bytes_per_sector;
    long fat_offset = cluster * 2;
    DISK_LBA fat_lba = first_fat_lba + (fat_offset / sector_size);
    long ent_offset = fat_offset % sector_size;
    *lba_out = fat_lba;
    *offset_out = ent_offset;
}
static RESULT next_cluster(long *cluster_out, FAT_FS *fs, long cluster) {
    if (cluster_out == NULL || !is_valid_cluster(fs, cluster)) {
        return RESULT_ERR_IO;
    }
    DISK_LBA cluster_lba = fs->first_data_sector + ((cluster - 2) * fs->header.bpb.sectors_per_cluster);
    if (cluster_lba + fs->header.bpb.sectors_per_cluster > fs->total_sectors || cluster_lba + fs->header.bpb.sectors_per_cluster > fs->partition.block_count) {
        return RESULT_ERR_IO;
    }
    DISK_LBA fat_lba;
    long fat_offset;
    fat_offset_for_cluster(&fat_lba, &fat_offset, fs, cluster);
    if (fat_lba >= fs->header.bpb.reserved_sectors + fs->header.bpb.sectors_per_fat) {
        return RESULT_ERR_IO;
    }
    if (fs->fat_sector_buf == NULL) {
        fs->fat_sector_buf = (uint16_t *)heap_malloc(fs->header.bpb.bytes_per_sector);
        if (fs->fat_sector_buf == NULL) {
            return RESULT_ERR_NOT_ENOUGH_MEM;
        }
    }
    RESULT res = disk_partition_read_exact(&(fs->partition), fs->fat_sector_buf, fat_lba, 1);
    if (res != RESULT_OK) {
        return res;
    }
    uint16_t next_cluster_value = fs->fat_sector_buf[fat_offset / sizeof(uint16_t)];
    if (next_cluster_value == 0xfff7 || next_cluster_value == 0 || next_cluster_value == 1 || (0xfff0 <= next_cluster_value && next_cluster_value <= 0xfff6) || (next_cluster_value < 0xfff0 && !is_valid_cluster(fs, next_cluster_value))) {
        // Bad, free, reserved, or out-of-range next cluster.
        return RESULT_ERR_IO;
    } else if (0xfff8 <= next_cluster_value) {
        *cluster_out = 0;
    } else {
        *cluster_out = next_cluster_value;
    }
    return RESULT_OK;
}
// Next cluster number is written back through `cluster_in_out`, or 0 if none found.
static RESULT read_cluster_and_advance(FAT_FS *fs, void *buf, long *cluster_in_out) {
    if (buf == NULL || cluster_in_out == NULL || !is_valid_cluster(fs, *cluster_in_out)) {
        return RESULT_ERR_IO;
    }
    long cluster_in = *cluster_in_out;
    DISK_LBA cluster_lba = fs->first_data_sector + ((cluster_in - 2) * fs->header.bpb.sectors_per_cluster);
    if (cluster_lba + fs->header.bpb.sectors_per_cluster > fs->total_sectors || cluster_lba + fs->header.bpb.sectors_per_cluster > fs->partition.block_count) {
        return RESULT_ERR_IO;
    }
    RESULT res = disk_partition_read_exact(&(fs->partition), buf, cluster_lba, fs->header.bpb.sectors_per_cluster);
    if (res != RESULT_OK) {
        return res;
    }
    res = next_cluster(cluster_in_out, fs, cluster_in);
    if (res != RESULT_OK) {
        return res;
    }
    return RESULT_OK;
}
static RESULT fat_read_dir(FAT_FS *fs, FAT16_DIRENT_VECTOR *dirents_out, FAT16_DIRENT const *dirent) {
    RESULT res;
    FAT16_DIRENT_VECTOR entries = {0};
    long cluster = dirent->cluster_num_lo; // TODO: Also read cluster_num_hi in FAT32
    long dirents_per_cluster = bytes_per_cluster(fs) / sizeof(FAT16_DIRENT);
    FAT16_DIRENT *dirent_buf = NULL;
    BITMAP visited_clusters = {NULL, 0};
    if (!is_valid_cluster(fs, cluster) || dirents_per_cluster == 0) {
        res = RESULT_ERR_IO;
        goto out;
    }
    dirent_buf = (FAT16_DIRENT *)heap_malloc(sizeof(FAT16_DIRENT) * (size_t)dirents_per_cluster);
    if (dirent_buf == NULL) {
        res = RESULT_ERR_NOT_ENOUGH_MEM;
        goto out;
    }
    visited_clusters.words_len = bitmap_needed_word_count((long)fs->cluster_count);
    visited_clusters.words = (BITMAP_WORD *)heap_malloc(sizeof(BITMAP_WORD) * (size_t)visited_clusters.words_len);
    if (visited_clusters.words == NULL) {
        res = RESULT_ERR_NOT_ENOUGH_MEM;
        goto out;
    }
    for (long i = 0; i < visited_clusters.words_len; i++) {
        visited_clusters.words[i] = 0;
    }
    while (cluster != 0) {
        uint32_t cluster_idx = (uint32_t)(cluster - 2);
        if (bitmap_is_bit_set(&(visited_clusters), cluster_idx)) {
            res = RESULT_ERR_IO;
            goto out;
        }
        bitmap_set_bit(&(visited_clusters), cluster_idx);
        res = read_cluster_and_advance(fs, dirent_buf, &cluster);
        if (res != RESULT_OK) {
            goto out;
        }
        for (long i = 0; i < dirents_per_cluster; i++) {
            res = vector_push(&(entries), &dirent_buf[i]);
            if (res != RESULT_OK) {
                goto out;
            }
        }
    }
    vector_move_to(&(entries), dirents_out);
    res = RESULT_OK;
out:
    heap_free(dirent_buf);
    heap_free(visited_clusters.words);
    return res;
}
static RESULT locate_dirent(FAT16_DIRENT *dirent_out, FAT_FS *fs, FS_PATH_ITEMS const *path_items) {
    assert(path_items->len != 0);
    FAT16_DIRENT_VECTOR current_dirents = {0};
    RESULT res = read_root_dir(fs, &current_dirents);
    if (res != RESULT_OK) {
        return res;
    }
    for (long i = 0; i < path_items->len; i++) {
        FAT16_DIRENT dirent;
        bool found = false;
        for (long j = 0; j < current_dirents.len; j++) {
            if (dirent_name_matches(&current_dirents.data[j], path_items->data[i])) {
                dirent = current_dirents.data[j];
                found = true;
                break;
            }
        }
        if (!found) {
            // File not found
            return RESULT_ERR_IO;
        }
        if (i != path_items->len - 1) {
            // Load next directory
            res = fat_read_dir(fs, &current_dirents, &dirent);
            if (res != RESULT_OK) {
                return res;
            }
        } else {
            *dirent_out = dirent;
        }
    }
    return RESULT_OK;
}

typedef struct OPENED_FILE {
    FS_OPENED_FILE base;
    FAT_FS *fs;
    FAT16_DIRENT dirent;
    long cluster;
    long last_cluster;
    long next_cluster;
    long offset_in_cluster;
    uint32_t file_offset;
    uint8_t *cluster_buf;
    BITMAP visited_clusters;

} OPENED_FILE;

static RESULT opened_file_read(OPENED_FILE *self, void *buf, long *byte_count_in_out);
static void opened_file_seek_beginning(OPENED_FILE *self);
static RESULT opened_file_seek_forward(OPENED_FILE *self, long size);
static long opened_file_tell(OPENED_FILE const *self);
static long opened_file_size(OPENED_FILE const *self);
static void opened_file_destroy(FS_OPENED_FILE *base);
static RESULT opened_file_read_vtable(FS_OPENED_FILE *base, void *buf, long *byte_count_in_out);
static void opened_file_seek_beginning_vtable(FS_OPENED_FILE *base);
static RESULT opened_file_seek_forward_vtable(FS_OPENED_FILE *base, long size);
static long opened_file_tell_vtable(FS_OPENED_FILE const *base);
static long opened_file_size_vtable(FS_OPENED_FILE const *base);

static FS_OPENED_FILE_VTABLE const s_opened_file_vtable = {
    .read = opened_file_read_vtable,
    .seek_beginning = opened_file_seek_beginning_vtable,
    .seek_forward = opened_file_seek_forward_vtable,
    .tell = opened_file_tell_vtable,
    .file_size = opened_file_size_vtable,
    .destroy = opened_file_destroy,
};

static OPENED_FILE *opened_file_from_base(FS_OPENED_FILE *base) {
    return (OPENED_FILE *)base;
}

static RESULT opened_file_read_vtable(FS_OPENED_FILE *base, void *buf, long *byte_count_in_out) {
    return opened_file_read(opened_file_from_base(base), buf, byte_count_in_out);
}

static void opened_file_seek_beginning_vtable(FS_OPENED_FILE *base) {
    opened_file_seek_beginning(opened_file_from_base(base));
}

static RESULT opened_file_seek_forward_vtable(FS_OPENED_FILE *base, long size) {
    return opened_file_seek_forward(opened_file_from_base(base), size);
}

static long opened_file_tell_vtable(FS_OPENED_FILE const *base) {
    return opened_file_tell((OPENED_FILE const *)base);
}

static long opened_file_size_vtable(FS_OPENED_FILE const *base) {
    return opened_file_size((OPENED_FILE const *)base);
}

static void opened_file_destroy(FS_OPENED_FILE *base) {
    OPENED_FILE *self = opened_file_from_base(base);
    heap_free(self->cluster_buf);
    heap_free(self->visited_clusters.words);
    heap_free(self);
}

static RESULT opened_file_read(OPENED_FILE *self, void *buf, long *byte_count_in_out) {
    if (byte_count_in_out == NULL) {
        return RESULT_ERR_INVALID_ARG;
    }
    long requested_size = *byte_count_in_out;
    *byte_count_in_out = 0;
    if (requested_size < 0 || (requested_size > 0 && buf == NULL)) {
        return RESULT_ERR_INVALID_ARG;
    }

    if (requested_size == 0 || self->file_offset >= self->dirent.size_bytes) {
        return RESULT_OK;
    }
    uint32_t remaining_file_size = self->dirent.size_bytes - self->file_offset;
    long read_limit = requested_size;
    if ((uint32_t)read_limit > remaining_file_size) {
        read_limit = (long)remaining_file_size;
    }

    long bytes_per_cluster = self->fs->header.bpb.sectors_per_cluster * self->fs->header.bpb.bytes_per_sector;

    long read_size = 0;
    uint8_t *dest = (uint8_t *)(buf);
    while (read_size < read_limit) {
        if (self->last_cluster != self->cluster) {
            if (!is_valid_cluster(self->fs, self->cluster)) {
                *byte_count_in_out = read_size;
                return RESULT_ERR_IO;
            }
            if (self->visited_clusters.words == NULL) {
                self->visited_clusters.words_len = bitmap_needed_word_count((long)self->fs->cluster_count);
                self->visited_clusters.words = (BITMAP_WORD *)heap_malloc(sizeof(BITMAP_WORD) * (size_t)self->visited_clusters.words_len);
                if (self->visited_clusters.words == NULL) {
                    self->visited_clusters.words_len = 0;
                    *byte_count_in_out = read_size;
                    return RESULT_ERR_NOT_ENOUGH_MEM;
                }
                for (long i = 0; i < self->visited_clusters.words_len; i++) {
                    self->visited_clusters.words[i] = 0;
                }
            }
            uint32_t cluster_idx = (uint32_t)(self->cluster - 2);
            if (bitmap_is_bit_set(&self->visited_clusters, cluster_idx)) {
                *byte_count_in_out = read_size;
                return RESULT_ERR_IO;
            }
            if (self->cluster_buf == NULL) {
                self->cluster_buf = (uint8_t *)heap_malloc((size_t)bytes_per_cluster);
                if (self->cluster_buf == NULL) {
                    *byte_count_in_out = read_size;
                    return RESULT_ERR_NOT_ENOUGH_MEM;
                }
            }
            long cluster = self->cluster;
            RESULT res = read_cluster_and_advance(self->fs, self->cluster_buf, &cluster);
            if (res != RESULT_OK) {
                *byte_count_in_out = read_size;
                return res;
            }
            bitmap_set_bit(&self->visited_clusters, cluster_idx);
            self->last_cluster = self->cluster;
            self->next_cluster = cluster;
        }
        long remaining_cluster_bytes = bytes_per_cluster - self->offset_in_cluster;
        long remaining_bytes = read_limit - read_size;
        long bytes_to_read = remaining_bytes < remaining_cluster_bytes ? remaining_bytes : remaining_cluster_bytes;
        memcpy(dest, &self->cluster_buf[self->offset_in_cluster], bytes_to_read);
        read_size += bytes_to_read;
        self->file_offset += (uint32_t)bytes_to_read;
        *byte_count_in_out = read_size;
        dest += bytes_to_read;
        self->offset_in_cluster += bytes_to_read;
        if (self->offset_in_cluster == bytes_per_cluster) {
            self->cluster = self->next_cluster;
            self->last_cluster = -1;
            self->offset_in_cluster = 0;
        }
    }
    return RESULT_OK;
}
static void opened_file_seek_beginning(OPENED_FILE *self) {
    self->cluster = self->dirent.cluster_num_lo;
    self->last_cluster = -1;
    self->offset_in_cluster = 0;
    self->file_offset = 0;
    if (self->visited_clusters.words != NULL) {
        for (long i = 0; i < self->visited_clusters.words_len; i++) {
            self->visited_clusters.words[i] = 0;
        }
    }
}
static RESULT opened_file_seek_forward(OPENED_FILE *self, long size) {
    long requested_size = size;
    if (requested_size < 0) {
        return RESULT_ERR_INVALID_ARG;
    }

    if (requested_size == 0 || self->file_offset >= self->dirent.size_bytes) {
        return RESULT_OK;
    }
    uint32_t remaining_file_size = self->dirent.size_bytes - self->file_offset;
    long read_limit = requested_size;
    if ((uint32_t)read_limit > remaining_file_size) {
        read_limit = (long)remaining_file_size;
    }

    long bytes_per_cluster = self->fs->header.bpb.sectors_per_cluster * self->fs->header.bpb.bytes_per_sector;
    long read_size = 0;
    while (read_size < read_limit) {
        if (self->last_cluster != self->cluster) {
            if (!is_valid_cluster(self->fs, self->cluster)) {
                return RESULT_ERR_IO;
            }
            if (self->visited_clusters.words == NULL) {
                self->visited_clusters.words_len = bitmap_needed_word_count((long)self->fs->cluster_count);
                self->visited_clusters.words = (BITMAP_WORD *)heap_malloc(sizeof(BITMAP_WORD) * (size_t)self->visited_clusters.words_len);
                if (self->visited_clusters.words == NULL) {
                    self->visited_clusters.words_len = 0;
                    return RESULT_ERR_NOT_ENOUGH_MEM;
                }
                for (long i = 0; i < self->visited_clusters.words_len; i++) {
                    self->visited_clusters.words[i] = 0;
                }
            }
            uint32_t cluster_idx = (uint32_t)(self->cluster - 2);
            if (bitmap_is_bit_set(&self->visited_clusters, cluster_idx)) {
                return RESULT_ERR_IO;
            }
            if (self->cluster_buf == NULL) {
                self->cluster_buf = (uint8_t *)heap_malloc((size_t)bytes_per_cluster);
                if (self->cluster_buf == NULL) {
                    return RESULT_ERR_NOT_ENOUGH_MEM;
                }
            }
            long cluster = self->cluster;
            RESULT res = read_cluster_and_advance(self->fs, self->cluster_buf, &cluster);
            if (res != RESULT_OK) {
                return res;
            }
            bitmap_set_bit(&self->visited_clusters, cluster_idx);
            self->last_cluster = self->cluster;
            self->next_cluster = cluster;
        }
        long remaining_cluster_bytes = bytes_per_cluster - self->offset_in_cluster;
        long remaining_bytes = read_limit - read_size;
        long bytes_to_read = remaining_bytes < remaining_cluster_bytes ? remaining_bytes : remaining_cluster_bytes;
        read_size += bytes_to_read;
        self->file_offset += (uint32_t)bytes_to_read;
        self->offset_in_cluster += bytes_to_read;
        if (self->offset_in_cluster == bytes_per_cluster) {
            self->cluster = self->next_cluster;
            self->last_cluster = -1;
            self->offset_in_cluster = 0;
        }
    }
    if (self->visited_clusters.words != NULL) {
        for (long i = 0; i < self->visited_clusters.words_len; i++) {
            self->visited_clusters.words[i] = 0;
        }
    }
    return RESULT_OK;
}
static long opened_file_tell(OPENED_FILE const *self) {
    return self->file_offset;
}
static long opened_file_size(OPENED_FILE const *self) {
    return self->dirent.size_bytes;
}
static RESULT fat_fs_open_file(FAT_FS *self, FS_OPENED_FILE **file_out, FS_PATH_ITEMS const *path_items) {
    if (file_out == NULL) {
        return RESULT_ERR_INVALID_ARG;
    }
    *file_out = NULL;
    FAT16_DIRENT dirent;
    RESULT res = locate_dirent(&dirent, self, path_items);
    if (res != RESULT_OK) {
        return res;
    }
    OPENED_FILE *file = heap_malloc(sizeof(OPENED_FILE));
    if (file == NULL) {
        return RESULT_ERR_NOT_ENOUGH_MEM;
    }
    file->base.vtable = &s_opened_file_vtable;
    file->fs = self;
    file->dirent = dirent;
    file->cluster = dirent.cluster_num_lo;
    file->last_cluster = -1;
    file->next_cluster = 0;
    file->offset_in_cluster = 0;
    file->file_offset = 0;
    file->cluster_buf = NULL;
    file->visited_clusters = (BITMAP){0};
    *file_out = &file->base;
    return RESULT_OK;
}
static RESULT fat_fs_read_dir(FAT_FS *self, FS_DIRENT_VECTOR *dirents_out, FS_PATH_ITEMS const *path_items) {
    RESULT res;
    FAT16_DIRENT dirent;
    FAT16_DIRENT_VECTOR dirents = {0};
    VECTOR(FS_DIRENT *) res_dirents = {0};
    FS_DIRENT *entry = NULL;
    if (dirents_out == NULL) {
        res = RESULT_ERR_INVALID_ARG;
        goto out;
    }
    if (path_items->len != 0) {
        res = locate_dirent(&dirent, self, path_items);
        if (res != RESULT_OK) {
            goto out;
        }
        if ((dirent.attrs & 0x10) == 0) {
            res = RESULT_ERR_INVALID_ARG;
            goto out;
        }
        res = fat_read_dir(self, &dirents, &dirent);
        if (res != RESULT_OK) {
            goto out;
        }
    } else {
        res = read_root_dir(self, &dirents);
        if (res != RESULT_OK) {
            goto out;
        }
    }
    for (long i = 0; i < dirents.len; i++) {
        FAT16_DIRENT const *raw_dirent = &dirents.data[i];
        if ((uint8_t)raw_dirent->file_name[0] == 0x00) {
            break;
        }
        if ((uint8_t)raw_dirent->file_name[0] == 0xe5 || raw_dirent->attrs == 0x0f || (raw_dirent->attrs & 0x08) != 0) {
            continue;
        }
        char name[13];
        format_short_name(name, raw_dirent->file_name);
        if (name[0] == '.' && (name[1] == '\0' || (name[1] == '.' && name[2] == '\0'))) {
            continue;
        }
        res = fs_dirent_create(
            &entry,
            name,
            raw_dirent->attrs,
            (raw_dirent->attrs & 0x10) != 0,
            raw_dirent->creation_time,
            raw_dirent->creation_date,
            raw_dirent->last_accessed_date,
            raw_dirent->last_modified_time,
            raw_dirent->last_modified_date,
            decode_fat_date_time(raw_dirent->last_modified_date, raw_dirent->last_modified_time),
            raw_dirent->size_bytes);
        if (res != RESULT_OK) {
            goto out;
        }
        res = vector_push(&(res_dirents), &entry);
        if (res != RESULT_OK) {
            goto out;
        }
        entry = NULL;
    }
    fs_free_dirents(dirents_out);
    vector_move_to(&(res_dirents), dirents_out);
    res = RESULT_OK;
out:
    fs_dirent_destroy(entry);
    fs_free_dirents(&res_dirents);
    return res;
}
static RESULT fat_fs_get_volume_info(FAT_FS *self, FS_VOLUME_INFO *volume_info_out) {
    RESULT res;
    FS_VOLUME_INFO volume_info;
    FAT16_DIRENT_VECTOR root_dirents = {0};
    uint16_t *fat_sector = NULL;
    if (volume_info_out == NULL) {
        res = RESULT_ERR_INVALID_ARG;
        goto out;
    }

    fat_sector = (uint16_t *)heap_malloc(self->header.bpb.bytes_per_sector);
    if (fat_sector == NULL) {
        res = RESULT_ERR_NOT_ENOUGH_MEM;
        goto out;
    }

    {
        uint32_t free_cluster_count = 0;
        uint32_t entries_per_sector = self->header.bpb.bytes_per_sector / sizeof(uint16_t);
        for (uint32_t sector_idx = 0; sector_idx < self->header.bpb.sectors_per_fat; sector_idx++) {
            DISK_LBA fat_lba = self->header.bpb.reserved_sectors + sector_idx;
            res = disk_partition_read_exact(&(self->partition), fat_sector, fat_lba, 1);
            if (res != RESULT_OK) {
                goto out;
            }
            for (uint32_t entry_idx = 0; entry_idx < entries_per_sector; entry_idx++) {
                uint32_t cluster = sector_idx * entries_per_sector + entry_idx;
                if (cluster < 2) {
                    continue;
                }
                if (cluster >= self->cluster_count + 2) {
                    break;
                }
                if (fat_sector[entry_idx] == 0) {
                    free_cluster_count++;
                }
            }
        }
        uint64_t bytes_per_cluster = (uint64_t)self->header.bpb.sectors_per_cluster * self->header.bpb.bytes_per_sector;
        volume_info.total_bytes = (uint64_t)self->total_sectors * self->header.bpb.bytes_per_sector;
        volume_info.free_bytes = (uint64_t)free_cluster_count * bytes_per_cluster;
    }

    res = read_root_dir(self, &root_dirents);
    if (res != RESULT_OK) {
        goto out;
    }
    for (long i = 0; i < root_dirents.len; i++) {
        FAT16_DIRENT const *dirent = &root_dirents.data[i];
        if ((uint8_t)dirent->file_name[0] == 0x00) {
            break;
        }
        if ((uint8_t)dirent->file_name[0] == 0xe5 || dirent->attrs == 0x0f || (dirent->attrs & 0x08) == 0) {
            continue;
        }
        for (size_t j = 0; j < 11; j++) {
            volume_info.label[j] = dirent->file_name[j];
        }
        volume_info.label[11] = '\0';
        break;
    }
    if (volume_info.label[0] == '\0') {
        for (size_t i = 0; i < 11; i++) {
            volume_info.label[i] = (char)self->header.ebpb.volume_label[i];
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
    volume_info.serial_num = self->header.ebpb.volume_serial;
    *volume_info_out = volume_info;
    res = RESULT_OK;
out:
    heap_free(fat_sector);
    return res;
}

static bool is_power_of_two(uint32_t value) {
    return value != 0 && (value & (value - 1)) == 0;
}

static RESULT validate_volume(FAT_FS *fs) {
    BPB const *bpb = &fs->header.bpb;
    if (fs->header.ebpb.boot_signature != 0xaa55 || bpb->bytes_per_sector != fs->partition.disk->block_size || bpb->bytes_per_sector < sizeof(FAT16_DIRENT) || bpb->bytes_per_sector % sizeof(FAT16_DIRENT) != 0 || !is_power_of_two(bpb->sectors_per_cluster) || bpb->sectors_per_cluster > 128 || bpb->reserved_sectors == 0 || bpb->fat_count == 0 || bpb->sectors_per_fat == 0 || bpb->root_ent_count == 0) {
        return RESULT_ERR_INVALID_ARG;
    }

    uint32_t total_sectors = bpb->total_sectors16 != 0 ? bpb->total_sectors16 : bpb->total_sectors32;
    if (total_sectors == 0 || total_sectors > fs->partition.block_count) {
        return RESULT_ERR_INVALID_ARG;
    }

    uint64_t root_dir_bytes = (uint64_t)bpb->root_ent_count * sizeof(FAT16_DIRENT);
    uint64_t root_dir_sectors = (root_dir_bytes + bpb->bytes_per_sector - 1) / bpb->bytes_per_sector;
    uint64_t root_dir_sector = bpb->reserved_sectors + (uint64_t)bpb->fat_count * bpb->sectors_per_fat;
    uint64_t first_data_sector = root_dir_sector + root_dir_sectors;
    if (first_data_sector >= total_sectors || first_data_sector > 0xffffffffu || root_dir_sector > 0xffffffffu || root_dir_sectors > 0xffffffffu) {
        return RESULT_ERR_INVALID_ARG;
    }

    uint32_t cluster_count = (total_sectors - (uint32_t)first_data_sector) / bpb->sectors_per_cluster;
    uint64_t fat_entry_count = (uint64_t)bpb->sectors_per_fat * bpb->bytes_per_sector / sizeof(uint16_t);
    if (cluster_count < 4085 || cluster_count > 65524 || fat_entry_count < (uint64_t)cluster_count + 2) {
        return RESULT_ERR_INVALID_ARG;
    }

    fs->total_sectors = total_sectors;
    fs->root_dir_sector = (uint32_t)root_dir_sector;
    fs->root_dir_sectors = (uint32_t)root_dir_sectors;
    fs->first_data_sector = (uint32_t)first_data_sector;
    fs->cluster_count = cluster_count;
    return RESULT_OK;
}

RESULT fat_mount(FS **fs_out, DISK_PARTITION *partition) {
    RESULT res;
    FAT_FS *fs = NULL;
    if (fs_out == NULL) {
        res = RESULT_ERR_INVALID_ARG;
        goto out;
    }
    *fs_out = NULL;
    if (partition->disk == NULL || partition->disk->block_size != sizeof(FAT16_HEADER) || partition->block_count == 0) {
        res = RESULT_ERR_INVALID_ARG;
        goto out;
    }
    fs = heap_malloc(sizeof(FAT_FS));
    if (fs == NULL) {
        res = RESULT_ERR_NOT_ENOUGH_MEM;
        goto out;
    }
    fs->base.vtable = &s_fat_fs_vtable;
    fs->partition = *partition;
    fs->fat_sector_buf = NULL;
    fs->total_sectors = 0;
    fs->root_dir_sector = 0;
    fs->root_dir_sectors = 0;
    fs->first_data_sector = 0;
    fs->cluster_count = 0;
    res = disk_partition_read_exact(partition, &fs->header, 0, 1);
    if (res != RESULT_OK) {
        goto out;
    }
    res = validate_volume(fs);
    if (res != RESULT_OK) {
        goto out;
    }
    *fs_out = &fs->base;
    fs = NULL;
    res = RESULT_OK;
out:
    if (fs != NULL) fat_fs_destroy(&fs->base);
    return res;
}

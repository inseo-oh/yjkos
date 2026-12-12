/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "fs_fat.hh"
#include "disk.hh"
#include "fs.hh"
#include "toolbox/memory.hh"
#include <kernel/result.hh>
#include <new.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.hh>
#include <vector.hh>

/* https://wiki.osdev.org/FAT#BPB_(BIOS_Parameter_Block) */
struct BPB {
    uint8_t jump_bytes[3];
    uint8_t oem_id[8];
    uint16_t bytes_per_sector;
    uint8_t sectors_per_cluster;
    uint16_t reserved_sectors;
    uint8_t fat_count;
    uint16_t root_directory_entries;
    uint16_t total_sector_count;
    uint8_t media_descriptor_type;
    uint16_t sectors_per_fat;   /* FAT12/FAT16 only */
    uint16_t sectors_per_track; /* Don't use if possible */
    uint16_t sides;             /* Don't use if possible */
    uint32_t hidden_sectors;
    uint32_t large_sector_count;
} __attribute__((packed));

/******************************************************************************/

/* https://wiki.osdev.org/FAT#FAT_12_and_FAT_16 */
struct EBPB_FAT16 {
    uint8_t drive_number; /* Don't use if possible */
    uint8_t reserved;
    uint8_t signature; /* Must be 0x28 or 0x29 */
    uint32_t volume_serial;
    uint8_t volume_label[11];
    uint8_t system_id_string[8];
    uint8_t boot_code[448];
    uint16_t boot_signature; /* 0xAA55 */
} __attribute__((packed));

struct FAT16_HEADER {
    BPB bpb;
    EBPB_FAT16 ebpb;
} __attribute__((packed));

/******************************************************************************/

struct DIRENT {
    char file_name[11];
    uint8_t attributes;
    uint8_t reserved0;
    uint8_t creation_time_tenths;
    uint16_t creation_time;
    uint16_t creation_date;
    uint16_t last_accessed_date;
    uint16_t cluster_number_high; /* FAT32 only */
    uint16_t last_modified_time;
    uint16_t last_modified_date;
    uint16_t cluster_number_low;
    uint32_t size_in_bytes;
} __attribute__((packed));
static bool dirent_name_matches(DIRENT const &dirent, char const *path_item) {
    char short_name[11];
    for (size_t i = 0; i < sizeof(short_name); i++) {
        short_name[i] = ' ';
    }
    size_t base_len = 0;
    size_t extension_len = 0;
    bool in_extension = false;
    for (size_t i = 0; path_item[i] != '\0'; i++) {
        char c = path_item[i];
        if (c == '.') {
            if (in_extension) {
                return false;
            }
            in_extension = true;
            continue;
        }
        if ('a' <= c && c <= 'z') {
            c -= 'a' - 'A';
        }
        if (in_extension) {
            if (extension_len == 3) {
                return false;
            }
            short_name[8 + extension_len] = c;
            extension_len++;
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

static void format_short_name(char *out, char const *name) {
    size_t name_len = 8;
    while (name_len > 0 && name[name_len - 1] == ' ') {
        name_len--;
    }
    size_t extension_len = 3;
    while (extension_len > 0 && name[8 + extension_len - 1] == ' ') {
        extension_len--;
    }
    size_t out_len = 0;
    for (size_t i = 0; i < name_len; i++) {
        out[out_len++] = name[i];
    }
    if (extension_len > 0) {
        out[out_len++] = '.';
        for (size_t i = 0; i < extension_len; i++) {
            out[out_len++] = name[8 + i];
        }
    }
    out[out_len] = '\0';
}

struct FS : u::fs::FS {
    FAT16_HEADER header;
    u::disk::PARTITION &partition;
    uint16_t *fat_buf;

    FS(u::disk::PARTITION &partition) : partition(partition), fat_buf(NULL) {}
    ~FS() {
        delete[] this->fat_buf;
    }
    krnl::RESULT open_file(u::fs::OPENED_FILE **out, tb::VECTOR<char *> const &path_items);
    krnl::RESULT read_dir(tb::VECTOR<u::fs::DIRENT *> *out, tb::VECTOR<char *> const &path_items);
};

static krnl::RESULT read_root_dir(FS &fs, tb::VECTOR<DIRENT> *out) {
    krnl::RESULT res;
    u::disk::LBA root_dir_lba = fs.header.bpb.reserved_sectors + fs.header.bpb.fat_count * fs.header.bpb.sectors_per_fat;
    long root_dir_size = fs.header.bpb.root_directory_entries * sizeof(DIRENT);
    DIRENT *dirent_buf = NULL;
    if (fs.header.bpb.bytes_per_sector == 0 || fs.header.bpb.bytes_per_sector != fs.partition.disk->block_size || root_dir_size % fs.header.bpb.bytes_per_sector != 0) {
        res = krnl::RESULT_ERR_INVALID_ARGUMENT;
        goto out;
    }
    dirent_buf = new (NOTHROW) DIRENT[fs.header.bpb.root_directory_entries];
    if (dirent_buf == NULL) {
        res = krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
        goto out;
    }
    res = fs.partition.read_exact(dirent_buf, root_dir_lba, root_dir_size / fs.header.bpb.bytes_per_sector);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    {
        tb::VECTOR<DIRENT> entries(dirent_buf, fs.header.bpb.root_directory_entries);
        entries.move_to(out);
        dirent_buf = NULL;
    }
out:
    delete[] dirent_buf;
    return res;
}
static long bytes_per_cluster(FS &fs) {
    return fs.header.bpb.sectors_per_cluster * fs.header.bpb.bytes_per_sector;
}
static void fat_offset_for_cluster(u::disk::LBA *lba_out, long *offset_out, FS &fs, long cluster) {
    u::disk::LBA first_fat_lba = fs.header.bpb.reserved_sectors;
    long sector_size = fs.header.bpb.bytes_per_sector;
    long fat_offset = cluster * 2;
    u::disk::LBA fat_lba = first_fat_lba + (fat_offset / sector_size);
    long ent_offset = fat_offset % sector_size;
    *lba_out = fat_lba;
    *offset_out = ent_offset;
}
/** Next cluster number is written back through `cluster`, or 0 if none found. */
static krnl::RESULT read_cluster(FS &fs, void *buf, long *cluster) {
    long cluster_in = *cluster;
    long root_dir_sectors = (fs.header.bpb.root_directory_entries * sizeof(DIRENT)) / fs.header.bpb.bytes_per_sector;
    u::disk::LBA first_data_lba = fs.header.bpb.reserved_sectors + (fs.header.bpb.fat_count * fs.header.bpb.sectors_per_fat) + root_dir_sectors;
    u::disk::LBA cluster_lba = first_data_lba + ((cluster_in - 2) * fs.header.bpb.sectors_per_cluster);
    krnl::RESULT res = fs.partition.read_exact(buf, cluster_lba, fs.header.bpb.sectors_per_cluster);
    if (res != krnl::RESULT_OK) {
        return res;
    }
    /* Read next cluster ******************************************************/
    u::disk::LBA fat_lba;
    long fat_offset;
    fat_offset_for_cluster(&fat_lba, &fat_offset, fs, cluster_in);
    if (fs.fat_buf == NULL) {
        fs.fat_buf = new (NOTHROW) uint16_t[fs.header.bpb.bytes_per_sector / sizeof(uint16_t)];
        if (fs.fat_buf == NULL) {
            return krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
        }
    }
    res = fs.partition.read_exact(fs.fat_buf, fat_lba, 1);
    if (res != krnl::RESULT_OK) {
        return res;
    }
    uint16_t fat_v = fs.fat_buf[fat_offset / sizeof(uint16_t)];
    if (fat_v == 0xfff7) {
        /* Bad cluster */
        return krnl::RESULT_ERR_IO;
    } else if (0xfff8 <= fat_v) {
        *cluster = 0;
    } else {
        *cluster = fat_v;
    }
    return krnl::RESULT_OK;
}
static krnl::RESULT read_dir(FS &fs, tb::VECTOR<DIRENT> *out, DIRENT const &dirent) {
    krnl::RESULT res;
    tb::VECTOR<DIRENT> entries;
    long cluster = dirent.cluster_number_low; /* TODO: Also read cluster_number_high in FAT32 */
    long dirent_per_cluster = bytes_per_cluster(fs) / sizeof(DIRENT);
    DIRENT *dirent_buf = new (NOTHROW) DIRENT[dirent_per_cluster];
    if (dirent_buf == NULL) {
        res = krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
        goto out;
    }
    while (cluster != 0) {
        res = read_cluster(fs, dirent_buf, &cluster);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        for (long i = 0; i < dirent_per_cluster; i++) {
            res = entries.push(&dirent_buf[i]);
            if (res != krnl::RESULT_OK) {
                goto out;
            }
        }
    }
    entries.move_to(out);
    res = krnl::RESULT_OK;
out:
    delete[] dirent_buf;
    return res;
}
static krnl::RESULT locate_dirent(DIRENT *out, FS &fs, tb::VECTOR<char *> const &path_items) {
    tb_assert(path_items.len() != 0);
    tb::VECTOR<DIRENT> curr_dir_contents;
    krnl::RESULT res = read_root_dir(fs, &curr_dir_contents);
    if (res != krnl::RESULT_OK) {
        return res;
    }
    for (long i = 0; i < path_items.len(); i++) {
        DIRENT dirent;
        bool found = false;
        for (long j = 0; j < curr_dir_contents.len(); j++) {
            if (dirent_name_matches(curr_dir_contents[j], path_items[i])) {
                dirent = curr_dir_contents[j];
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
            res = read_dir(fs, &curr_dir_contents, dirent);
            if (res != krnl::RESULT_OK) {
                return res;
            }
        } else {
            *out = dirent;
        }
    }
    return krnl::RESULT_OK;
}

struct OPENED_FILE : u::fs::OPENED_FILE {
    FS &fs;
    DIRENT ent;
    long cluster;
    long last_cluster;
    long next_cluster;
    long offset_in_cluster;
    uint32_t file_offset;
    uint8_t *cluster_buf;

    OPENED_FILE(FS &fs, DIRENT const &ent)
        : fs(fs), ent(ent), cluster(ent.cluster_number_low), last_cluster(-1),
          offset_in_cluster(0), file_offset(0), cluster_buf(NULL) {}
    ~OPENED_FILE() {
        delete[] this->cluster_buf;
    }
    krnl::RESULT read(void *buf, long *size);
};
krnl::RESULT OPENED_FILE::read(void *buf, long *size) {
    if (size == NULL) {
        return krnl::RESULT_ERR_INVALID_ARGUMENT;
    }
    long requested_size = *size;
    *size = 0;
    if (requested_size < 0 || (requested_size > 0 && buf == NULL)) {
        return krnl::RESULT_ERR_INVALID_ARGUMENT;
    }

    if (requested_size == 0 || this->file_offset >= this->ent.size_in_bytes) {
        return krnl::RESULT_OK;
    }
    uint32_t remaining_file_size = this->ent.size_in_bytes - this->file_offset;
    long read_limit = requested_size;
    if ((uint32_t)read_limit > remaining_file_size) {
        read_limit = (long)remaining_file_size;
    }

    long bytes_per_cluster = this->fs.header.bpb.sectors_per_cluster * this->fs.header.bpb.bytes_per_sector;

    long read_size = 0;
    uint8_t *dest = static_cast<uint8_t *>(buf);
    while (read_size < read_limit) {
        if (this->last_cluster != this->cluster) {
            if (this->cluster_buf == NULL) {
                this->cluster_buf = new (NOTHROW) uint8_t[bytes_per_cluster];
                if (this->cluster_buf == NULL) {
                    *size = read_size;
                    return krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
                }
            }
            long cluster = this->cluster;
            krnl::RESULT res = read_cluster(this->fs, this->cluster_buf, &cluster);
            if (res != krnl::RESULT_OK) {
                *size = read_size;
                return res;
            }
            this->last_cluster = this->cluster;
            this->next_cluster = cluster;
        }
        long remaining_cluster_bytes = bytes_per_cluster - this->offset_in_cluster;
        long remaining_bytes = read_limit - read_size;
        long bytes_to_read = remaining_bytes < remaining_cluster_bytes ? remaining_bytes : remaining_cluster_bytes;
        tb::memory::copy(dest, &this->cluster_buf[this->offset_in_cluster], bytes_to_read);
        read_size += bytes_to_read;
        this->file_offset += (uint32_t)bytes_to_read;
        *size = read_size;
        dest += bytes_to_read;
        this->offset_in_cluster += bytes_to_read;
        if (this->offset_in_cluster == bytes_per_cluster) {
            this->cluster = this->next_cluster;
            this->offset_in_cluster = 0;
        }
    }
    return krnl::RESULT_OK;
}
krnl::RESULT FS::open_file(u::fs::OPENED_FILE **out, tb::VECTOR<char *> const &path_items) {
    if (out == NULL) {
        return krnl::RESULT_ERR_INVALID_ARGUMENT;
    }
    *out = NULL;
    DIRENT dirent;
    krnl::RESULT res = locate_dirent(&dirent, *this, path_items);
    if (res != krnl::RESULT_OK) {
        return res;
    }
    *out = new (NOTHROW) OPENED_FILE(*this, dirent);
    if (*out == NULL) {
        return krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
    }
    return krnl::RESULT_OK;
}
krnl::RESULT FS::read_dir(tb::VECTOR<u::fs::DIRENT *> *out, tb::VECTOR<char *> const &path_items) {
    if (out == NULL) {
        return krnl::RESULT_ERR_INVALID_ARGUMENT;
    }
    DIRENT dirent;
    tb::VECTOR<DIRENT> dirents;
    krnl::RESULT res;
    if (path_items.len() != 0) {
        res = locate_dirent(&dirent, *this, path_items);
        if (res != krnl::RESULT_OK) {
            return res;
        }
        if ((dirent.attributes & 0x10) == 0) {
            return krnl::RESULT_ERR_INVALID_ARGUMENT;
        }
        res = ::read_dir(*this, &dirents, dirent);
        if (res != krnl::RESULT_OK) {
            return res;
        }
    } else {
        res = ::read_root_dir(*this, &dirents);
        if (res != krnl::RESULT_OK) {
            return res;
        }
    }
    tb::VECTOR<u::fs::DIRENT *> res_dirents;
    for (long i = 0; i < dirents.len(); i++) {
        DIRENT const &raw_dirent = dirents[i];
        if ((uint8_t)raw_dirent.file_name[0] == 0x00) {
            break;
        }
        if ((uint8_t)raw_dirent.file_name[0] == 0xe5 || raw_dirent.attributes == 0x0f || (raw_dirent.attributes & 0x08) != 0) {
            continue;
        }
        char name[13];
        format_short_name(name, raw_dirent.file_name);
        if (name[0] == '.' && (name[1] == '\0' || (name[1] == '.' && name[2] == '\0'))) {
            continue;
        }
        u::fs::DIRENT *entry = NULL;
        res = u::fs::DIRENT::create(
            &entry,
            name,
            raw_dirent.attributes,
            raw_dirent.creation_time,
            raw_dirent.creation_date,
            raw_dirent.last_accessed_date,
            raw_dirent.last_modified_time,
            raw_dirent.last_modified_date,
            raw_dirent.size_in_bytes);
        if (res != krnl::RESULT_OK) {
            u::fs::free_dirents(&res_dirents);
            return res;
        }
        res = res_dirents.push(&entry);
        if (res != krnl::RESULT_OK) {
            delete entry;
            u::fs::free_dirents(&res_dirents);
            return res;
        }
    }
    u::fs::free_dirents(out);
    res_dirents.move_to(out);
    return krnl::RESULT_OK;
}

krnl::RESULT u::fat::mount(u::fs::FS **fs_out, u::disk::PARTITION &partition) {
    if (fs_out == NULL) {
        return krnl::RESULT_ERR_INVALID_ARGUMENT;
    }
    *fs_out = NULL;
    FS *fs = new (NOTHROW) FS(partition);
    if (fs == NULL) {
        return krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
    }
    krnl::RESULT res = partition.read_exact(&fs->header, 0, 1);
    if (res != krnl::RESULT_OK) {
        delete fs;
        return res;
    }
    *fs_out = fs;
    return krnl::RESULT_OK;
}

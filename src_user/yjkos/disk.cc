/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "disk.hh"
#include <kernel/result.hh>
#include <new.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.hh>
#include <toolbox/base.hh>
#include <toolbox/endian.hh>
#include <toolbox/memory.hh>
#include <toolbox/util.hh>
#include <vector.hh>

static void to_abs_block_range(size_t *firstaddr_out, u::disk::PARTITION *self, u::disk::LBA block_addr, size_t *blockcount_inout) {
    tb_assert(self->block_count > 0);
    size_t disk_first_block_addr = self->start_block_addr;
    size_t disk_last_block_addr = self->start_block_addr + (self->block_count - 1);
    size_t first_abs_addr = 0;
    size_t final_block_count = *blockcount_inout;
    if (disk_last_block_addr - disk_first_block_addr < block_addr) {
        final_block_count = 0;
    } else {
        first_abs_addr = disk_first_block_addr + block_addr;
        if (disk_last_block_addr - first_abs_addr + 1 < final_block_count) {
            final_block_count = disk_last_block_addr - first_abs_addr + 1;
        }
    }
    *firstaddr_out = first_abs_addr;
    *blockcount_inout = final_block_count;
}

krnl::RESULT u::disk::PARTITION::read(void *buf, u::disk::LBA block_addr, size_t *block_count) {
    size_t final_block_count = *block_count;
    size_t first_abs_addr = 0;
    to_abs_block_range(&first_abs_addr, this, block_addr, &final_block_count);
    if (final_block_count != 0) {
        krnl::RESULT res = this->disk->read(buf, first_abs_addr, final_block_count);
        if (res != krnl::RESULT_OK) {
            return res;
        }
    }
    *block_count = final_block_count;
    return krnl::RESULT_OK;
}

krnl::RESULT u::disk::PARTITION::write(void *buf, u::disk::LBA block_addr, size_t *block_count) {
    size_t first_abs_addr = 0;
    size_t final_block_count = *block_count;
    to_abs_block_range(&first_abs_addr, this, block_addr, &final_block_count);
    if (final_block_count != 0) {
        krnl::RESULT res = this->disk->write(buf, first_abs_addr, final_block_count);
        if (res != krnl::RESULT_OK) {
            return res;
        }
    }
    *block_count = final_block_count;
    return krnl::RESULT_OK;
}

krnl::RESULT u::disk::PARTITION::read_exact(void *buf, u::disk::LBA block_addr, size_t block_count) {
    size_t new_block_count = block_count;
    krnl::RESULT res = this->read(buf, block_addr, &new_block_count);
    if (res != krnl::RESULT_OK) {
        return res;
    }
    if (new_block_count != block_count) {
        return krnl::RESULT_ERR_INVALID_ARGUMENT;
    }
    return krnl::RESULT_OK;
}

krnl::RESULT u::disk::PARTITION::write_exact(void *buf, u::disk::LBA block_addr, size_t block_count) {
    size_t new_block_count = block_count;
    krnl::RESULT res = this->write(buf, block_addr, &new_block_count);
    if (res != krnl::RESULT_OK) {
        return res;
    }
    if (new_block_count != block_count) {
        return krnl::RESULT_ERR_INVALID_ARGUMENT;
    }
    return krnl::RESULT_OK;
}

struct mbr_entry {
    uint32_t start_lba;
    uint32_t sector_count;
    uint8_t partition_type;
    uint8_t flags;
};

static void mbr_entry_at(struct mbr_entry *out, uint8_t const *ptr) {
    out->flags = ptr[0x0];
    out->partition_type = ptr[0x4];
    out->start_lba = tb::u32le_at(&ptr[0x8]);
    out->sector_count = tb::u32le_at(&ptr[0xc]);
}

/******************************************************************************/

static tb::VECTOR<u::disk::DISK *> s_disks;

krnl::RESULT u::disk::register_disk(u::disk::DISK *disk) {
    return s_disks.push(&disk);
}

static tb::VECTOR<u::disk::PARTITION *> s_partitions;

size_t u::disk::partition_count(void) {
    return (size_t)s_partitions.len();
}

krnl::RESULT u::disk::get_partition(char drive_letter, u::disk::PARTITION **partition_out) {
    if (partition_out == NULL) {
        return krnl::RESULT_ERR_INVALID_ARGUMENT;
    }
    if ('a' <= drive_letter && drive_letter <= 'z') {
        drive_letter -= 'a' - 'A';
    }
    if (drive_letter < 'A' || 'Z' < drive_letter) {
        return krnl::RESULT_ERR_INVALID_ARGUMENT;
    }
    size_t partition_index = drive_letter - 'A';
    if (partition_index >= (size_t)s_partitions.len()) {
        return krnl::RESULT_ERR_INVALID_ARGUMENT;
    }
    *partition_out = s_partitions[partition_index];
    return krnl::RESULT_OK;
}

static krnl::RESULT register_partition(u::disk::DISK *disk, u::disk::LBA start_block_addr, size_t block_count) {
    krnl::RESULT res;
    if (26 <= s_partitions.len()) {
        return krnl::RESULT_ERR_INVALID_ARGUMENT;
    }
    u::disk::PARTITION *part = new (NOTHROW) u::disk::PARTITION;
    if (part == NULL) {
        res = krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
        goto fail;
    }
    part->disk = disk;
    part->start_block_addr = start_block_addr;
    part->block_count = block_count;
    res = s_partitions.push(&part);
    if (res < 0) {
        goto fail;
    }
    goto out;
fail:
    delete part;
out:
    return res;
}
static bool parse_mbr(u::disk::DISK *disk, uint8_t const *first_block, size_t block_size) {
    enum {
        MBR_BLOCK_SIZE = 512
    };
    /* TODO: support block sizes other than 512. */
    tb_assert(MBR_BLOCK_SIZE == block_size);
    if ((first_block[510] != 0x55) || (first_block[511] != 0xaa)) {
        /* No valid MBR */
        return false;
    }
    struct mbr_entry mbrentries[4];
    mbr_entry_at(&mbrentries[0], &first_block[0x1be]);
    mbr_entry_at(&mbrentries[1], &first_block[0x1ce]);
    mbr_entry_at(&mbrentries[2], &first_block[0x1de]);
    mbr_entry_at(&mbrentries[3], &first_block[0x1ee]);
    disk->printf("---------- master boot record ----------\n");
    disk->printf("    flags  type  start     approx. size\n");
    for (size_t i = 0; i < sizeof(mbrentries) / sizeof(*mbrentries); i++) {
        if (mbrentries[i].partition_type == 0x00) {
            continue;
        }
        disk->printf("[%u] %02x     %02x    %08x  %u MiB\n", i, mbrentries[i].flags, mbrentries[i].partition_type, mbrentries[i].start_lba, tb::util::size_to_blocks(mbrentries[i].sector_count, (1024 * 1024 / MBR_BLOCK_SIZE)));
    }
    disk->printf("----------------------------------------\n");
    for (size_t i = 0; i < sizeof(mbrentries) / sizeof(*mbrentries); i++) {
        if (mbrentries[i].partition_type == 0x00) {
            continue;
        }
        krnl::RESULT res = register_partition(disk, mbrentries[i].start_lba, mbrentries[i].sector_count);
        if (res != krnl::RESULT_OK) {
            disk->printf("failed to register partition at index %u (error %x)\n", i, (unsigned)res);
        }
    }
    return true;
}
void u::disk::discover_partitions(void) {
    for (long i = 0; i < s_disks.len(); i++) {
        u::disk::DISK *disk = s_disks[i];
        uint8_t *first_block = NULL;
        do {
            krnl::RESULT res;
            first_block = new (NOTHROW) uint8_t[disk->block_size];
            if (first_block == NULL) {
                disk->printf("not enough memory to read first block\n");
                goto partition_table_fail;
            }
            res = disk->read(first_block, 0, 1);
            if (res != krnl::RESULT_OK) {
                disk->printf("failed to read first block (error %x)\n", (unsigned)res);
                goto partition_table_fail;
            }
            break;
        partition_table_fail:
            delete[] first_block;
            first_block = NULL;
        } while (0);

        /* Try to read MBR from it ********************************************/
        if ((first_block != NULL) && parse_mbr(disk, first_block, disk->block_size)) {
            disk->printf("MBR loaded\n");
        } else {
            disk->printf("no known partition table found.\n");
        }
        delete[] first_block;
    }
}

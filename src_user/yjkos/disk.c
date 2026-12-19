// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include "disk.h"
#include <kernel/result.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <toolbox/assert.h>
#include <toolbox/base.h>
#include <toolbox/heap.h>
#include <toolbox/util.h>
#include <vector.h>

static void to_abs_block_range(size_t *first_block_addr_out, DISK_PARTITION *partition, DISK_LBA block_addr, size_t *block_count_in_out) {
    assert(partition->block_count > 0);
    size_t disk_first_block_addr = partition->start_block_addr;
    size_t disk_last_block_addr = partition->start_block_addr + (partition->block_count - 1);
    size_t first_abs_addr = 0;
    size_t final_block_count = *block_count_in_out;
    if (disk_last_block_addr - disk_first_block_addr < block_addr) {
        final_block_count = 0;
    } else {
        first_abs_addr = disk_first_block_addr + block_addr;
        if (disk_last_block_addr - first_abs_addr + 1 < final_block_count) {
            final_block_count = disk_last_block_addr - first_abs_addr + 1;
        }
    }
    *first_block_addr_out = first_abs_addr;
    *block_count_in_out = final_block_count;
}

RESULT disk_partition_read(DISK_PARTITION *self, void *buf, DISK_LBA block_addr, size_t *block_count_in_out) {
    size_t final_block_count = *block_count_in_out;
    size_t first_abs_addr = 0;
    to_abs_block_range(&first_abs_addr, self, block_addr, &final_block_count);
    if (final_block_count != 0) {
        RESULT res = self->disk->vtable->read(self->disk, buf, first_abs_addr, final_block_count);
        if (res != RESULT_OK) {
            return res;
        }
    }
    *block_count_in_out = final_block_count;
    return RESULT_OK;
}

RESULT disk_partition_write(DISK_PARTITION *self, void *buf, DISK_LBA block_addr, size_t *block_count_in_out) {
    size_t first_abs_addr = 0;
    size_t final_block_count = *block_count_in_out;
    to_abs_block_range(&first_abs_addr, self, block_addr, &final_block_count);
    if (final_block_count != 0) {
        RESULT res = self->disk->vtable->write(self->disk, buf, first_abs_addr, final_block_count);
        if (res != RESULT_OK) {
            return res;
        }
    }
    *block_count_in_out = final_block_count;
    return RESULT_OK;
}

RESULT disk_partition_read_exact(DISK_PARTITION *self, void *buf, DISK_LBA block_addr, size_t block_count) {
    size_t new_block_count = block_count;
    RESULT res = disk_partition_read(self, buf, block_addr, &new_block_count);
    if (res != RESULT_OK) {
        return res;
    }
    if (new_block_count != block_count) {
        return RESULT_ERR_INVALID_ARG;
    }
    return RESULT_OK;
}

RESULT disk_partition_write_exact(DISK_PARTITION *self, void *buf, DISK_LBA block_addr, size_t block_count) {
    size_t new_block_count = block_count;
    RESULT res = disk_partition_write(self, buf, block_addr, &new_block_count);
    if (res != RESULT_OK) {
        return res;
    }
    if (new_block_count != block_count) {
        return RESULT_ERR_INVALID_ARG;
    }
    return RESULT_OK;
}

typedef struct MBR_PARTITION_ENTRY {
    uint32_t start_lba;
    uint32_t sector_count;
    uint8_t partition_type;
    uint8_t flags;
} MBR_PARTITION_ENTRY;

static void mbr_entry_at(struct MBR_PARTITION_ENTRY *entry_out, uint8_t const *entry_bytes) {
    entry_out->flags = entry_bytes[0x0];
    entry_out->partition_type = entry_bytes[0x4];
    entry_out->start_lba = *((uint32_t *)&entry_bytes[0x8]);
    entry_out->sector_count = *((uint32_t *)&entry_bytes[0xc]);
}

//==========================================================================*===

static VECTOR(DISK *) s_disks = {0};
RESULT disk_register_disk(DISK *disk) {
    return vector_push(&(s_disks), &disk);
}

static VECTOR(DISK_PARTITION *) s_partitions = {0};
size_t disk_partition_count(void) {
    return (size_t)s_partitions.len;
}

RESULT disk_get_partition(char drive_letter, DISK_PARTITION **partition_out) {
    if (partition_out == NULL) {
        return RESULT_ERR_INVALID_ARG;
    }
    if ('a' <= drive_letter && drive_letter <= 'z') {
        drive_letter -= 'a' - 'A';
    }
    if (drive_letter < 'A' || 'Z' < drive_letter) {
        return RESULT_ERR_INVALID_ARG;
    }
    size_t partition_idx = drive_letter - 'A';
    if (partition_idx >= (size_t)s_partitions.len) {
        return RESULT_ERR_INVALID_ARG;
    }
    *partition_out = s_partitions.data[partition_idx];
    return RESULT_OK;
}

static RESULT register_partition(DISK *disk, DISK_LBA start_block_addr, size_t block_count) {
    RESULT res;
    if (26 <= s_partitions.len) {
        return RESULT_ERR_INVALID_ARG;
    }
    DISK_PARTITION *part = heap_malloc(sizeof(DISK_PARTITION));
    if (part == NULL) {
        res = RESULT_ERR_NOT_ENOUGH_MEM;
        goto fail;
    }
    part->disk = disk;
    part->start_block_addr = start_block_addr;
    part->block_count = block_count;
    res = vector_push(&(s_partitions), &part);
    if (res != RESULT_OK) {
        goto fail;
    }
    goto out;
fail:
    heap_free(part);
out:
    return res;
}
static bool parse_mbr(DISK *disk, uint8_t const *first_block, size_t block_size) {
    enum {
        MBR_BLOCK_SIZE = 512
    };
    // TODO: support block sizes other than 512.
    assert(MBR_BLOCK_SIZE == block_size);
    if ((first_block[510] != 0x55) || (first_block[511] != 0xaa)) {
        // No valid MBR
        return false;
    }
    struct MBR_PARTITION_ENTRY mbrentries[4];
    mbr_entry_at(&mbrentries[0], &first_block[0x1be]);
    mbr_entry_at(&mbrentries[1], &first_block[0x1ce]);
    mbr_entry_at(&mbrentries[2], &first_block[0x1de]);
    mbr_entry_at(&mbrentries[3], &first_block[0x1ee]);
    for (size_t i = 0; i < sizeof(mbrentries) / sizeof(*mbrentries); i++) {
        if (mbrentries[i].partition_type == 0x00) {
            continue;
        }
        RESULT res = register_partition(disk, mbrentries[i].start_lba, mbrentries[i].sector_count);
        if (res != RESULT_OK) {
            disk->vtable->log(disk, "failed to register partition at index %u (error %x)\n", i, (unsigned)res);
        }
    }
    return true;
}
void disk_discover_partitions(void) {
    for (long i = 0; i < s_disks.len; i++) {
        DISK *disk = s_disks.data[i];
        uint8_t *first_block = NULL;
        do {
            RESULT res;
            first_block = heap_malloc(disk->block_size);
            if (first_block == NULL) {
                disk->vtable->log(disk, "not enough memory to read first block\n");
                goto partition_table_fail;
            }
            res = disk->vtable->read(disk, first_block, 0, 1);
            if (res != RESULT_OK) {
                disk->vtable->log(disk, "failed to read first block (error %x)\n", (unsigned)res);
                goto partition_table_fail;
            }
            break;
        partition_table_fail:
            heap_free(first_block);
            first_block = NULL;
        } while (0);

        // Try to read MBR from it =============================================
        if ((first_block != NULL) && !parse_mbr(disk, first_block, disk->block_size)) {
            disk->vtable->log(disk, "no known partition table found.\n");
        }
        heap_free(first_block);
    }
}

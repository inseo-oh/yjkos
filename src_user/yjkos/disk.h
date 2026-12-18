// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once

#include <kernel/result.h>
#include <stddef.h>
#include <stdint.h>

typedef uint32_t DISK_LBA;
typedef struct DISK DISK;

typedef struct DISK_VTABLE {
    RESULT (*write)(DISK *self, void const *buf, DISK_LBA block_addr, size_t block_count);
    RESULT (*read)(DISK *self, void *buf, DISK_LBA block_addr, size_t block_count);
    void (*log)(DISK *self, char const *fmt, ...);
    void (*destroy)(DISK *self);
} DISK_VTABLE;

typedef struct DISK {
    DISK_VTABLE const *vtable;
    size_t block_size;
} DISK;

typedef struct DISK_PARTITION {
    DISK *disk;
    DISK_LBA start_block_addr;
    size_t block_count;
} DISK_PARTITION;

RESULT disk_partition_read(DISK_PARTITION *self, void *buf, DISK_LBA block_addr, size_t *block_count_in_out);
RESULT disk_partition_write(DISK_PARTITION *self, void *buf, DISK_LBA block_addr, size_t *block_count_in_out);
RESULT disk_partition_read_exact(DISK_PARTITION *self, void *buf, DISK_LBA block_addr, size_t block_count);
RESULT disk_partition_write_exact(DISK_PARTITION *self, void *buf, DISK_LBA block_addr, size_t block_count);

RESULT disk_register_disk(DISK *disk);
void disk_discover_partitions(void);
size_t disk_partition_count(void);
RESULT disk_get_partition(char drive_letter, DISK_PARTITION **partition_out);

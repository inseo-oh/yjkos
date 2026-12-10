/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

#ifndef USER_YJKOS_DISK_H__
#define USER_YJKOS_DISK_H__
#include <kernel/result.hh>
#include <stddef.h>
#include <stdint.h>

namespace u {

namespace disk {

typedef uint32_t LBA;

struct DISK {
    virtual ~DISK() {}
    virtual krnl::RESULT write(void const *buf, LBA block_addr, size_t block_count) = 0;
    virtual krnl::RESULT read(void *buf, LBA block_addr, size_t block_count) = 0;
    virtual void printf(char const *fmt, ...) = 0;
    size_t block_size;
};

struct PARTITION {
    DISK *disk;
    LBA start_block_addr;
    size_t block_count;

    krnl::RESULT read(void *buf, LBA block_addr, size_t *block_count);
    krnl::RESULT write(void *buf, LBA block_addr, size_t *block_count);
    krnl::RESULT read_exact(void *buf, LBA block_addr, size_t block_count);
    krnl::RESULT write_exact(void *buf, LBA block_addr, size_t block_count);
};

krnl::RESULT register_disk(u::disk::DISK *disk);
void discover_partitions(void);

/** Returns the number of discovered partitions. */
size_t partition_count(void);

/** Gets a discovered partition by its drive letter (A through Z). */
krnl::RESULT get_partition(char drive_letter, PARTITION **partition_out);

} // namespace disk

} // namespace u

#endif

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

/** A physical block device with a fixed block size. */
struct DISK {
    virtual ~DISK() {}
    /**
     * Writes `block_count` blocks starting at the absolute device LBA.
     * @param buf Source buffer containing at least `block_count * block_size` bytes.
     * @param block_addr Absolute device LBA of the first block.
     * @param block_count Number of blocks to write.
     * @return `krnl::RESULT_OK` on success, otherwise an error result.
     */
    virtual krnl::RESULT write(void const *buf, LBA block_addr, size_t block_count) = 0;
    /**
     * Reads `block_count` blocks starting at the absolute device LBA.
     * @param buf Destination buffer with room for at least `block_count * block_size` bytes.
     * @param block_addr Absolute device LBA of the first block.
     * @param block_count Number of blocks to read.
     * @return `krnl::RESULT_OK` on success, otherwise an error result.
     */
    virtual krnl::RESULT read(void *buf, LBA block_addr, size_t block_count) = 0;
    /**
     * Writes a formatted diagnostic message associated with this disk.
     * @param fmt printf-style format string and its matching arguments.
     */
    virtual void printf(char const *fmt, ...) = 0;
    size_t block_size; /**< Size of one block in bytes. */
};

/** A range of blocks within a disk, addressed relative to its start. */
struct PARTITION {
    DISK *disk;             /**< Underlying physical disk. */
    LBA start_block_addr;   /**< Absolute LBA of the first partition block. */
    size_t block_count;     /**< Number of blocks in the partition. */

    /**
     * Reads blocks, clipping the request at the partition end.
     * @param buf Destination buffer.
     * @param block_addr Partition-relative LBA of the first block.
     * @param block_count On input, requested blocks; on success, actual blocks read.
     * @return `krnl::RESULT_OK` on success, otherwise an error result.
     */
    krnl::RESULT read(void *buf, LBA block_addr, size_t *block_count);
    /**
     * Writes blocks, clipping the request at the partition end.
     * @param buf Source buffer.
     * @param block_addr Partition-relative LBA of the first block.
     * @param block_count On input, requested blocks; on success, actual blocks written.
     * @return `krnl::RESULT_OK` on success, otherwise an error result.
     */
    krnl::RESULT write(void *buf, LBA block_addr, size_t *block_count);
    /**
     * Reads the exact requested range; returns invalid argument if it exceeds the partition.
     * @param buf Destination buffer.
     * @param block_addr Partition-relative LBA of the first block.
     * @param block_count Number of blocks to read.
     * @return `krnl::RESULT_OK` on success, otherwise an error result.
     */
    krnl::RESULT read_exact(void *buf, LBA block_addr, size_t block_count);
    /**
     * Writes the exact requested range; returns invalid argument if it exceeds the partition.
     * @param buf Source buffer.
     * @param block_addr Partition-relative LBA of the first block.
     * @param block_count Number of blocks to write.
     * @return `krnl::RESULT_OK` on success, otherwise an error result.
     */
    krnl::RESULT write_exact(void *buf, LBA block_addr, size_t block_count);
};

/** Registers a disk for later partition discovery. Ownership transfers to the disk subsystem. */
krnl::RESULT register_disk(u::disk::DISK *disk);
/** Reads registered disks' MBRs and registers their primary partitions. */
void discover_partitions(void);

/** Returns the number of discovered partitions. */
size_t partition_count(void);

/** Gets a discovered partition by its drive letter (A through Z). */
krnl::RESULT get_partition(char drive_letter, PARTITION **partition_out);

} // namespace disk

} // namespace u

#endif

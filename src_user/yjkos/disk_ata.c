// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include "disk_ata.h"
#include "disk.h"
#include <kernel/phys.h>
#include <kernel/result.h>
#include <toolbox/heap.h>
#include <toolbox/heap.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.h>
#include <toolbox/base.h>
#include <string.h>
#include <user/syscall.h>

// ACS-3 6.2 Status field
#define ATA_STATUSFLAG_ERR (1U << 0)
#define ATA_STATUSFLAG_DRQ (1U << 3)
#define ATA_STATUSFLAG_DF (1U << 5)
#define ATA_STATUSFLAG_RDY (1U << 6)
#define ATA_STATUSFLAG_BSY (1U << 7)

typedef enum ATA_CMD {
    ATA_CMD_FLUSH_CACHE = 0xe7,     // ACS-3 7.10
    ATA_CMD_IDENTIFY_DEVICE = 0xec, // ACS-3 7.12
    ATA_CMD_READ_SECTORS = 0x20,    // ACS-3 7.28
    ATA_CMD_WRITE_SECTORS = 0x30    // ACS-3 7.67
} ATA_CMD;

// Maximum sector count for a 28-bit transfer command.
#define ATA_MAX_SECTORS_PER_TRANSFER 256
#define ATA_SECTOR_SIZE 512

typedef struct ATA_DATA_BUF {
    uint16_t data[256];
} ATA_DATA_BUF;

struct ATA_CHANNEL;

typedef struct ATA_CHANNEL {
    uint16_t io_iobase;
    uint16_t ctrl_iobase;
    int8_t last_selected_drive; // -1: No device was selected before
    bool bus_lock_flag;
    bool irq_received;
} ATA_CHANNEL;
static ATA_CHANNEL *s_ata_channels[2];

typedef struct ATA_DISK {
    DISK base;
    int8_t drive_id;
    ATA_CHANNEL *channel;
    bool supports_flush_cache;

} ATA_DISK;

static DISK_VTABLE const s_ata_disk_vtable;

typedef enum IOREG {
    IOREG_DATA,
    IOREG_ERROR = 1,    // read
    IOREG_FEATURES = 1, // write
    IOREG_SECTORCOUNT = 2,
    IOREG_LBA_LO = 3,
    IOREG_LBA_MID = 4,
    IOREG_LBA_HI = 5,
    IOREG_DRIVE_AND_HEAD = 6,
    IOREG_STATUS = 7, // read
    IOREG_CMD = 7     // write
} IOREG;

#define DRIVE_AND_HEAD_FLAG_DRV (1U << 4)
#define DRIVE_AND_HEAD_FLAG_LBA (1U << 6)

static void io_delay() {
    syscall_io_out8(0x80, 0);
}
static void io_out8(ATA_CHANNEL *self, IOREG reg, uint8_t data) {
    syscall_io_out8(self->io_iobase + reg, data);
}
static void io_out16(ATA_CHANNEL *self, IOREG reg, uint16_t data) {
    syscall_io_out16(self->io_iobase + reg, data);
}
static uint8_t io_in8(ATA_CHANNEL *self, IOREG reg) {
    return syscall_io_in8(self->io_iobase + reg);
}
static uint16_t io_in16(ATA_CHANNEL *self, IOREG reg) {
    return syscall_io_in16(self->io_iobase + reg);
}
static void io_in16_rep(ATA_CHANNEL *self, IOREG reg, void *buf, size_t len) {
    syscall_io_in16_rep(self->io_iobase + reg, buf, len);
}

typedef enum CTRLREG {
    CTRLREG_ALT_STATUS = 0, // read
    CTRLREG_DEV_CTRL = 0    // write
} CTRLREG;

#define DEV_CTRL_FLAG_NIEN (1U << 1)
#define DEV_CTRL_FLAG_SRST (1U << 2)
#define DEV_CTRL_FLAG_HOB (1U << 7)

static void ctrl_out8(ATA_CHANNEL *self, CTRLREG reg, uint8_t data) {
    syscall_io_out8(self->ctrl_iobase + reg, data);
}

static uint8_t ctrl_in8(ATA_CHANNEL *self, CTRLREG reg) {
    return syscall_io_in8(self->ctrl_iobase + reg);
}

static uint8_t read_status(ATA_CHANNEL *self) {
    return ctrl_in8(self, CTRLREG_ALT_STATUS);
}

static void bus_printf(ATA_CHANNEL *self, char const *fmt, ...) {
    va_list ap;

    printf("ATA(%X): ", self->io_iobase);
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
}

static void drive_vprintf(ATA_CHANNEL *self, int drive, char const *fmt, va_list ap) {
    printf("ATA(%X)Disk(%d): ", self->io_iobase, drive);
    vprintf(fmt, ap);
}
static void drive_printf(ATA_CHANNEL *self, int drive, char const *fmt, ...) {
    va_list ap;

    va_start(ap, fmt);
    drive_vprintf(self, drive, fmt, ap);
    va_end(ap);
}

static void reset_bus(ATA_CHANNEL *self) {
    uint8_t reg_val = ctrl_in8(self, CTRLREG_DEV_CTRL);
    reg_val &= ~(DEV_CTRL_FLAG_NIEN | DEV_CTRL_FLAG_HOB);
    reg_val |= DEV_CTRL_FLAG_SRST;
    ctrl_out8(self, CTRLREG_DEV_CTRL, reg_val);
    io_delay();
    reg_val &= ~DEV_CTRL_FLAG_SRST;
    ctrl_out8(self, CTRLREG_DEV_CTRL, reg_val);
}

static void select_drive(ATA_CHANNEL *self, int8_t drive) {
    assert((0 == drive) || (1 == drive));
    uint8_t reg_val = io_in8(self, IOREG_DRIVE_AND_HEAD);
    if (drive == 0) {
        reg_val &= ~DRIVE_AND_HEAD_FLAG_DRV;
    } else {
        reg_val |= DRIVE_AND_HEAD_FLAG_DRV;
    }
    reg_val |= DRIVE_AND_HEAD_FLAG_LBA;
    io_out8(self, IOREG_DRIVE_AND_HEAD, reg_val);
    if (self->last_selected_drive != drive) {
        for (size_t i = 0; i < 14; i++) {
            read_status(self);
        }
        self->last_selected_drive = drive;
    }
}

static void soft_reset(ATA_CHANNEL *self) {
    reset_bus(self);
}
static void select_disk(ATA_DISK *self) {
    select_drive(self->channel, self->drive_id);
}
static void set_features_reg(ATA_CHANNEL *self, uint16_t feature_val) {
    io_out8(self, IOREG_FEATURES, feature_val);
}
static void set_sector_count(ATA_CHANNEL *self, uint16_t sector_count) {
    io_out8(self, IOREG_SECTORCOUNT, sector_count);
}
static void set_lba_regs(ATA_CHANNEL *self, uint32_t lba) {
    io_out8(self, IOREG_LBA_LO, lba);
    io_out8(self, IOREG_LBA_MID, lba >> 8);
    io_out8(self, IOREG_LBA_HI, lba >> 16);
    uint8_t drive_head_reg_val = io_in8(self, IOREG_DRIVE_AND_HEAD);
    drive_head_reg_val = (drive_head_reg_val & ~0x0fU) | ((lba >> 24) & 0x0fU);
    io_out8(self, IOREG_DRIVE_AND_HEAD, drive_head_reg_val);
}
static void set_drive_head_reg(ATA_CHANNEL *self, uint8_t reg_val) {
    uint8_t drive_head_reg_val = io_in8(self, IOREG_DRIVE_AND_HEAD);
    // Note that we preserve lower 3-bit, which contains upper 4-bit of LBA.
    // (ACS-3 calls these bits as "reserved", and maybe this is the reason?)
    drive_head_reg_val = (reg_val & ~0x0fU) | (drive_head_reg_val & 0x0fU);
    io_out8(self, IOREG_DRIVE_AND_HEAD, drive_head_reg_val);
}
static uint32_t read_lba_from_regs(ATA_CHANNEL *self) {
    uint32_t lba_lo = io_in8(self, IOREG_LBA_LO);
    uint32_t lba_mid = io_in8(self, IOREG_LBA_MID);
    uint32_t lba_hi = io_in8(self, IOREG_LBA_HI);
    uint32_t lba_top4bit = io_in8(self, IOREG_DRIVE_AND_HEAD) & 0x0F;
    return (lba_top4bit << 24) | (lba_hi << 16) | (lba_mid << 8) | lba_lo;
}

static void issue_cmd(ATA_CHANNEL *self, ATA_CMD cmd) {
    io_out8(self, IOREG_CMD, cmd);
}
static bool get_irq_flag(ATA_CHANNEL *self) {
    return self->irq_received;
}
static void clear_irq_flag(ATA_CHANNEL *self) {
    self->irq_received = false;
}
static void read_ata_data_words(struct ATA_DATA_BUF *data_buf_out, ATA_CHANNEL *self) {
    io_in16_rep(self, IOREG_DATA, data_buf_out->data, sizeof(data_buf_out->data) / sizeof(*data_buf_out->data));
}
static void write_ata_data_words(ATA_CHANNEL *self, struct ATA_DATA_BUF *buf) {
    for (size_t i = 0; i < 256; i++) {
        io_out16(self, IOREG_DATA, buf->data[i]);
        io_delay();
    }
}

static RESULT register_disk(ATA_DISK *disk);
static RESULT init_ctrl(uint16_t io_base, uint16_t ctrl_base, uint8_t irq, size_t channel_idx) {
    RESULT result = RESULT_OK;
    uint8_t bus_status;
    ATA_CHANNEL *channel = heap_malloc(sizeof(ATA_CHANNEL));
    if (channel == NULL) {
        result = RESULT_ERR_NOT_ENOUGH_MEM;
        goto fail;
    }
    channel->irq_received = false;
    channel->io_iobase = io_base;
    channel->ctrl_iobase = ctrl_base;
    channel->last_selected_drive = -1;

    bus_status = read_status(channel);
    if ((bus_status & 0x7f) == 0x7f) {
        bus_printf(channel, "seems to be floating(got status byte %#x)\n", bus_status);
        result = RESULT_ERR_IO;
        goto fail;
    }
    // Prepare to receive IRQs =================================================
    s_ata_channels[channel_idx] = channel;
    syscall_pic_unmask_irq(irq);
    reset_bus(channel);
    // Some systems seem to fire IRQ after reset. ==============================
    for (uint8_t i = 0; i < 255; i++) {
        if (channel->irq_received) {
            channel->irq_received = false;
            break;
        }
        io_delay();
    }
    for (int8_t drive = 0; drive < 2; drive++) {
        select_drive(channel, drive);
        ATA_DISK *disk = heap_malloc(sizeof(ATA_DISK));
        if (disk == NULL) {
            drive_printf(channel, drive, "not enough memory to register disk\n");
            continue;
        }
        disk->base.vtable = &s_ata_disk_vtable;
        disk->drive_id = drive;
        disk->base.block_size = 512;
        disk->channel = channel;
        disk->supports_flush_cache = false;
        RESULT res = register_disk(disk);
        if (res != RESULT_OK) {
            if (res != RESULT_ERR_IO) {
                drive_printf(channel, drive, "failed to initialize disk (Error %lx: %s)\n", (unsigned)res, strerror(res));
            }
            heap_free(disk);
            continue;
        }
    }
    goto out;
fail:
    heap_free(channel);
out:
    return result;
}

enum {
    CHANNEL0_IRQ = 14,
    CHANNEL1_IRQ = 15,
    CHANNEL0_IO_BASE = 0x1F0,
    CHANNEL0_CTRL_BASE = 0x3F6,
    CHANNEL1_IO_BASE = 0x170,
    CHANNEL1_CTRL_BASE = 0x376
};

static void handle_irq(ATA_CHANNEL *channel) {
    channel->irq_received = true;
    io_in8(channel, IOREG_STATUS);
}

void disk_ata_init(void) {
    RESULT res = init_ctrl(CHANNEL0_IO_BASE, CHANNEL0_CTRL_BASE, CHANNEL0_IRQ, 0);
    if (res != RESULT_OK) {
        printf("disk_ata: [channel0] failed to initialize (error %x: %s)\n", (unsigned)res, strerror(res));
    }
    res = init_ctrl(CHANNEL1_IO_BASE, CHANNEL1_CTRL_BASE, CHANNEL1_IRQ, 1);
    if (res != RESULT_OK) {
        printf("disk_ata: [channel1] failed to initialize (error %x: %s)\n", (unsigned)res, strerror(res));
    }
}
void disk_ata_check_and_handle_irqs(void) {
    uint32_t irq_mask = (1U << CHANNEL0_IRQ) | (1U << CHANNEL1_IRQ);
    uint32_t pending_irqs = syscall_pic_poll_irq(irq_mask);
    if (pending_irqs == 0) {
        return;
    }
    if (s_ata_channels[0] != NULL && (pending_irqs & (1 << CHANNEL0_IRQ))) {
        handle_irq(s_ata_channels[0]);
    }
    if (s_ata_channels[1] != NULL && (pending_irqs & (1 << CHANNEL1_IRQ))) {
        handle_irq(s_ata_channels[1]);
    }
}
//==========================================================================*===

#define ATA_TIMEOUT_MS 5000
#define MAX_RETRIES 3

static RESULT wait_irq(ATA_DISK *disk) {
    enum { STATUS_POLL_MS = 10 };
    RESULT res;
    uint64_t start_ms = syscall_get_uptime_ms();
    uint64_t last_check_ms = 0;
    bool ok = false;
    while ((syscall_get_uptime_ms() - start_ms) < ATA_TIMEOUT_MS) {
        disk_ata_check_and_handle_irqs();
        if (STATUS_POLL_MS <= (syscall_get_uptime_ms() - last_check_ms)) {
            uint8_t disk_status = read_status(disk->channel);
            if (disk_status & (ATA_STATUSFLAG_ERR | ATA_STATUSFLAG_DF)) {
                res = RESULT_ERR_IO;
                goto out;
            }
            last_check_ms = syscall_get_uptime_ms();
        }
        if (get_irq_flag(disk->channel)) {
            clear_irq_flag(disk->channel);
            ok = true;
            break;
        }
    }
    if (!ok) {
        res = RESULT_ERR_IO;
        goto out;
    }
    res = RESULT_OK;
out:
    return res;
}

static RESULT wait_busy_clear(ATA_DISK *disk) {
    RESULT res;
    uint64_t start_ms = syscall_get_uptime_ms();
    bool ok = false;
    while ((syscall_get_uptime_ms() - start_ms) < ATA_TIMEOUT_MS) {
        uint8_t disk_status = read_status(disk->channel);
        if (disk_status & (ATA_STATUSFLAG_ERR | ATA_STATUSFLAG_DF)) {
            res = RESULT_ERR_IO;
            goto out;
        }
        if (!(disk_status & ATA_STATUSFLAG_BSY)) {
            ok = true;
            break;
        }
    }
    if (!ok) {
        res = RESULT_ERR_IO;
        goto out;
    }
    res = RESULT_OK;
    goto out;
out:
    return res;
}

static RESULT wait_busy_clear_irq(ATA_DISK *disk) {
    RESULT res;
    while (1) {
        res = wait_irq(disk);
        if (res != RESULT_OK) {
            goto out;
        }
        if (!(read_status(disk->channel) & ATA_STATUSFLAG_BSY)) {
            break;
        }
    }
    goto out;
out:
    return res;
}

static RESULT wait_drq_set(ATA_DISK *disk) {
    RESULT res;
    uint64_t start_ms = syscall_get_uptime_ms();
    bool ok = false;
    while ((syscall_get_uptime_ms() - start_ms) < ATA_TIMEOUT_MS) {
        uint8_t disk_status = read_status(disk->channel);
        if (disk_status & (ATA_STATUSFLAG_ERR | ATA_STATUSFLAG_DF)) {
            res = RESULT_ERR_IO;
            goto out;
        }
        if (disk_status & ATA_STATUSFLAG_DRQ) {
            ok = true;
            break;
        }
    }
    if (!ok) {
        res = RESULT_ERR_IO;
        goto out;
    }
    res = RESULT_OK;
    goto out;
out:
    return res;
}

static void extract_identify_str(uint8_t *dest, struct ATA_DATA_BUF *raw_data, size_t first_word, size_t last_word) {
    for (size_t i = first_word; i <= last_word; i++) {
        dest[(i - first_word) * 2] = raw_data->data[i] >> 8;
        dest[(i - first_word) * 2 + 1] = raw_data->data[i];
    }
}

typedef struct IDENTIFY_RESULT {
    uint8_t serial[41];
    uint8_t firmware[9];
    uint8_t model_num[41];
    bool supports_flush_cache;
} IDENTIFY_RESULT;

static RESULT identify_device(IDENTIFY_RESULT *identify_result_out, ATA_DISK *disk) {
    RESULT res;
    bool ok;
    uint64_t start_ms;

    select_disk(disk);
    set_lba_regs(disk->channel, 0);
    issue_cmd(disk->channel, ATA_CMD_IDENTIFY_DEVICE);
    uint8_t disk_status = read_status(disk->channel);
    if (disk_status == 0) {
        // Disk is not there
        res = RESULT_ERR_IO;
        goto out;
    }
    res = wait_busy_clear_irq(disk);
    if (res != RESULT_OK) {
        goto out;
    }

    // Wait for DRQ. wait_drq_set() isn't used, because we also check LBA outputs
    // while waiting.

    start_ms = syscall_get_uptime_ms();
    ok = false;
    while ((syscall_get_uptime_ms() - start_ms) < ATA_TIMEOUT_MS) {
        uint32_t lba = read_lba_from_regs(disk->channel);
        if ((lba & 0xffff00U) != 0) {
            // Not an ATA device
            res = RESULT_ERR_IO;
            goto out;
        }
        uint8_t disk_status = read_status(disk->channel);
        if (disk_status & (ATA_STATUSFLAG_ERR | ATA_STATUSFLAG_DF)) {
            res = RESULT_ERR_IO;
            goto out;
        }
        if (disk_status & ATA_STATUSFLAG_DRQ) {
            ok = true;
            break;
        }
    }
    if (!ok) {
        res = RESULT_ERR_IO;
        goto out;
    }
    struct ATA_DATA_BUF buf;
    read_ata_data_words(&buf, disk->channel);
    memset(identify_result_out, 0, sizeof(*identify_result_out));
    extract_identify_str(identify_result_out->serial, &buf, 10, 19);
    extract_identify_str(identify_result_out->firmware, &buf, 23, 26);
    extract_identify_str(identify_result_out->model_num, &buf, 27, 46);
    identify_result_out->supports_flush_cache = (buf.data[83] & 0xc000) == 0x4000 && (buf.data[83] & 0x1000) != 0;
    goto out;
out:
    return res;
}

static RESULT flush_cache(ATA_DISK *disk) {
    RESULT res;
    select_disk(disk);
    issue_cmd(disk->channel, ATA_CMD_FLUSH_CACHE);
    res = wait_busy_clear(disk);
    if (res != RESULT_OK) {
        goto out;
    }
    goto out;
out:
    return res;
}
static RESULT try_write_pio(ATA_DISK *disk, uint8_t const *src_buf, size_t sector_count) {
    RESULT res;
    issue_cmd(disk->channel, ATA_CMD_WRITE_SECTORS);
    for (size_t sector = 0; sector < sector_count; sector++) {
        struct ATA_DATA_BUF buf;
        res = wait_busy_clear(disk);
        if (res != RESULT_OK) {
            goto out;
        }
        res = wait_drq_set(disk);
        if (res != RESULT_OK) {
            goto out;
        }
        for (size_t i = 0; i < 256; i++) {
            buf.data[i] = ((uint32_t)src_buf[1] << 8) | src_buf[0];
            src_buf += 2;
        }
        write_ata_data_words(disk->channel, &buf);
        res = wait_busy_clear_irq(disk);
        if (res != RESULT_OK) {
            goto out;
        }
    }
out:
    return res;
}
static RESULT try_write(ATA_DISK *disk, uint8_t const *src_buf, uint32_t lba, size_t sector_count) {
    RESULT res;
    select_disk(disk);
    set_features_reg(disk->channel, 0);
    if (sector_count == ATA_MAX_SECTORS_PER_TRANSFER) {
        set_sector_count(disk->channel, 0);
    } else {
        set_sector_count(disk->channel, sector_count);
    }
    set_lba_regs(disk->channel, lba);
    res = try_write_pio(disk, src_buf, sector_count);
    if (res != RESULT_OK) {
        goto out;
    }
    res = wait_busy_clear(disk);
    if (res != RESULT_OK) {
        drive_printf(disk->channel, disk->drive_id, "failed to wait for write to finish\n");
        goto out;
    }
    if (!disk->supports_flush_cache) {
        res = RESULT_OK;
        goto out;
    }
    res = flush_cache(disk);
    if (res != RESULT_OK) {
        drive_printf(disk->channel, disk->drive_id, "disk flush failed after writing\n");
        goto out;
    }
out:
    return res;
}
static RESULT ata_disk_write(ATA_DISK *self, void const *buf, DISK_LBA lba, size_t sector_count) {
    if (sector_count == 0) {
        return RESULT_OK;
    }
    RESULT res;
    size_t remaining_sector_count = sector_count;
    uint32_t current_lba = lba;
    uint8_t const *src_buf = (uint8_t const *)(buf);

    while (remaining_sector_count > 0) {
        for (int retry_count = 0;; retry_count++) {
            size_t current_sector_count = remaining_sector_count;
            if (ATA_MAX_SECTORS_PER_TRANSFER < remaining_sector_count) {
                current_sector_count = ATA_MAX_SECTORS_PER_TRANSFER;
            }
            res = try_write(self, src_buf, current_lba, current_sector_count);
            if (res != RESULT_OK) {
                goto try_failed;
            }
            remaining_sector_count -= current_sector_count;
            current_lba += current_sector_count;
            src_buf += current_sector_count * ATA_SECTOR_SIZE;
            break;
        try_failed:
            if (retry_count == MAX_RETRIES) {
                goto out;
            }
            drive_printf(self->channel, self->drive_id, "error %x occured (retry_count %u/%u)\n", (unsigned)res, retry_count + 1, MAX_RETRIES);
        }
    }
    res = RESULT_OK;
    goto out;
out:
    return res;
}
static RESULT try_read_pio(ATA_DISK *disk, uint8_t *dest_buf, size_t sector_count) {
    RESULT res;
    issue_cmd(disk->channel, ATA_CMD_READ_SECTORS);
    for (size_t sector = 0; sector < sector_count; sector++) {
        struct ATA_DATA_BUF buf;
        res = wait_busy_clear_irq(disk);
        if (res != RESULT_OK) {
            goto out;
        }
        res = wait_drq_set(disk);
        if (res != RESULT_OK) {
            goto out;
        }
        read_ata_data_words(&buf, disk->channel);
        for (size_t i = 0; i < 256; i++) {
            *(dest_buf++) = buf.data[i];
            *(dest_buf++) = buf.data[i] >> 8;
        }
    }
out:
    return res;
}
static RESULT try_read(ATA_DISK *disk, uint8_t *dest_buf, uint32_t lba, size_t sector_count) {
    RESULT res;
    select_disk(disk);
    set_features_reg(disk->channel, 0);
    if (sector_count == ATA_MAX_SECTORS_PER_TRANSFER) {
        set_sector_count(disk->channel, 0);
    } else {
        set_sector_count(disk->channel, sector_count);
    }
    set_lba_regs(disk->channel, lba);
    res = try_read_pio(disk, dest_buf, sector_count);
    return res;
}
static RESULT ata_disk_read(ATA_DISK *self, void *buf, DISK_LBA lba, size_t sector_count) {
    if (sector_count == 0) {
        return RESULT_OK;
    }
    RESULT res;
    size_t remaining_sector_count = sector_count;
    uint32_t current_lba = lba;
    uint8_t *dest_buf = (uint8_t *)(buf);

    while (remaining_sector_count > 0) {
        for (int retry_count = 0;; retry_count++) {
            size_t current_sector_count = remaining_sector_count;
            if (ATA_MAX_SECTORS_PER_TRANSFER < remaining_sector_count) {
                current_sector_count = ATA_MAX_SECTORS_PER_TRANSFER;
            }
            res = try_read(self, dest_buf, current_lba, current_sector_count);
            if (res != RESULT_OK) {
                goto try_failed;
            }
            remaining_sector_count -= current_sector_count;
            current_lba += current_sector_count;
            dest_buf += current_sector_count * ATA_SECTOR_SIZE;
            break;
        try_failed:
            if (retry_count == MAX_RETRIES) {
                goto out;
            }
            drive_printf(self->channel, self->drive_id, "error %x occured (retry_count %u/%u)\n", (unsigned)res, retry_count + 1, MAX_RETRIES);
        }
    }
    res = RESULT_OK;
    goto out;
out:
    return res;
}

static RESULT disk_write(DISK *base, void const *buf, DISK_LBA lba, size_t sector_count) {
    return ata_disk_write((ATA_DISK *)base, buf, lba, sector_count);
}

static RESULT disk_read(DISK *base, void *buf, DISK_LBA lba, size_t sector_count) {
    return ata_disk_read((ATA_DISK *)base, buf, lba, sector_count);
}

static void disk_log(DISK *base, char const *fmt, ...) {
    ATA_DISK *self = (ATA_DISK *)base;
    va_list ap;
    va_start(ap, fmt);
    drive_vprintf(self->channel, self->drive_id, fmt, ap);
    va_end(ap);
}

static void disk_destroy(DISK *base) {
    heap_free(base);
}

static DISK_VTABLE const s_ata_disk_vtable = {
    .write = disk_write,
    .read = disk_read,
    .log = disk_log,
    .destroy = disk_destroy,
};

static RESULT register_disk(ATA_DISK *disk) {
    RESULT res;
    IDENTIFY_RESULT result;
    res = identify_device(&result, disk);
    if (res != RESULT_OK) {
        goto fail;
    }
    disk->supports_flush_cache = result.supports_flush_cache;
    res = disk_register_disk(&disk->base);
    if (res != RESULT_OK) {
        goto fail;
    }
    drive_printf(disk->channel, disk->drive_id, "Found disk: [%s]\n", result.model_num);
    drive_printf(disk->channel, disk->drive_id, "            FW [%s]    SN [%s]\n", result.firmware, result.serial);
    goto out;
fail:
out:
    return res;
}

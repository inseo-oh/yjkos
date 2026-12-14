/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "disk_ata.hh"
#include "disk.hh"
#include <kernel/phys.hh>
#include <kernel/result.hh>
#include <new.hh>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.hh>
#include <toolbox/base.hh>
#include <toolbox/memory.hh>
#include <toolbox/string.hh>
#include <user/syscall.hh>

/* ACS-3 6.2 Status field */
#define ATA_STATUSFLAG_ERR (1U << 0)
#define ATA_STATUSFLAG_DRQ (1U << 3)
#define ATA_STATUSFLAG_DF (1U << 5)
#define ATA_STATUSFLAG_RDY (1U << 6)
#define ATA_STATUSFLAG_BSY (1U << 7)

enum ATA_CMD {
    ATA_CMD_FLUSH_CACHE = 0xe7,     /* ACS-3 7.10 */
    ATA_CMD_IDENTIFY_DEVICE = 0xec, /* ACS-3 7.12 */
    ATA_CMD_READ_SECTORS = 0x20,    /* ACS-3 7.28 */
    ATA_CMD_WRITE_SECTORS = 0x30    /* ACS-3 7.67 */
};

/* Maximum sector count for a 28-bit transfer command. */
#define ATA_MAX_SECTORS_PER_TRANSFER 256
#define ATA_SECTOR_SIZE 512

struct ata_data_buf {
    uint16_t data[256];
};

struct BUS;

struct BUS {
    uint16_t io_iobase;
    uint16_t ctrl_iobase;
    int8_t last_selected_drive; /* -1: No device was selected before */
    bool bus_lock_flag;
    bool got_irq;
};
static BUS *s_buses[2];

struct DISK : public u::disk::DISK {
    int8_t drive_id;
    BUS *bus;
    bool supports_flush_cache;

    virtual krnl::RESULT write(void const *buf, u::disk::LBA block_addr, size_t block_count);
    virtual krnl::RESULT read(void *buf, u::disk::LBA block_addr, size_t block_count);
    virtual void printf(char const *fmt, ...);
};

enum IOREG {
    IOREG_DATA,
    IOREG_ERROR = 1,    /* read */
    IOREG_FEATURES = 1, /* write */
    IOREG_SECTORCOUNT = 2,
    IOREG_LBA_LO = 3,
    IOREG_LBA_MID = 4,
    IOREG_LBA_HI = 5,
    IOREG_DRIVE_AND_HEAD = 6,
    IOREG_STATUS = 7, /* read */
    IOREG_COMMAND = 7 /* write */
};

#define DRIVE_AND_HEAD_FLAG_DRV (1U << 4)
#define DRIVE_AND_HEAD_FLAG_LBA (1U << 6)

static void iodelay() {
    u::syscall::io_out8(0x80, 0);
}
static void io_out8(BUS *self, IOREG reg, uint8_t data) {
    u::syscall::io_out8(self->io_iobase + reg, data);
}
static void io_out16(BUS *self, IOREG reg, uint16_t data) {
    u::syscall::io_out16(self->io_iobase + reg, data);
}
static uint8_t io_in8(BUS *self, IOREG reg) {
    return u::syscall::io_in8(self->io_iobase + reg);
}
static uint16_t io_in16(BUS *self, IOREG reg) {
    return u::syscall::io_in16(self->io_iobase + reg);
}
static void io_in16_rep(BUS *self, IOREG reg, void *buf, size_t len) {
    u::syscall::io_in16_rep(self->io_iobase + reg, buf, len);
}

enum CTRLREG {
    CTRLREG_ALTERNATE_STATUS = 0, /* read */
    CTRLREG_DEVICE_CONTROL = 0    /* write */
};

#define DRVICE_CONTROL_FLAG_NIEN (1U << 1)
#define DRVICE_CONTROL_FLAG_SRST (1U << 2)
#define DRVICE_CONTROL_FLAG_HOB (1U << 7)

static void ctrl_out8(BUS *self, CTRLREG reg, uint8_t data) {
    u::syscall::io_out8(self->ctrl_iobase + reg, data);
}

static uint8_t ctrl_in8(BUS *self, CTRLREG reg) {
    return u::syscall::io_in8(self->ctrl_iobase + reg);
}

static uint8_t read_status(BUS *self) {
    return ctrl_in8(self, CTRLREG_ALTERNATE_STATUS);
}

static void bus_printf(BUS *self, char const *fmt, ...) {
    va_list ap;

    tb_printf("disk_ata(%x): ", self->io_iobase);
    va_start(ap, fmt);
    tb_vprintf(fmt, ap);
    va_end(ap);
}

static void drive_vprintf(BUS *self, int drive, char const *fmt, va_list ap) {
    tb_printf("disk_ata(%x)drive(%d): ", self->io_iobase, drive);
    tb_vprintf(fmt, ap);
}
static void drive_printf(BUS *self, int drive, char const *fmt, ...) {
    va_list ap;

    va_start(ap, fmt);
    drive_vprintf(self, drive, fmt, ap);
    va_end(ap);
}

static void reset_bus(BUS *self) {
    uint8_t regval = ctrl_in8(self, CTRLREG_DEVICE_CONTROL);
    regval &= ~(DRVICE_CONTROL_FLAG_NIEN | DRVICE_CONTROL_FLAG_HOB);
    regval |= DRVICE_CONTROL_FLAG_SRST;
    ctrl_out8(self, CTRLREG_DEVICE_CONTROL, regval);
    iodelay();
    regval &= ~DRVICE_CONTROL_FLAG_SRST;
    ctrl_out8(self, CTRLREG_DEVICE_CONTROL, regval);
}

static void select_drive(BUS *self, int8_t drive) {
    tb_assert((0 == drive) || (1 == drive));
    uint8_t regval = io_in8(self, IOREG_DRIVE_AND_HEAD);
    if (drive == 0) {
        regval &= ~DRIVE_AND_HEAD_FLAG_DRV;
    } else {
        regval |= DRIVE_AND_HEAD_FLAG_DRV;
    }
    regval |= DRIVE_AND_HEAD_FLAG_LBA;
    io_out8(self, IOREG_DRIVE_AND_HEAD, regval);
    if (self->last_selected_drive != drive) {
        for (size_t i = 0; i < 14; i++) {
            read_status(self);
        }
        self->last_selected_drive = drive;
    }
}

static void soft_reset(BUS *self) {
    reset_bus(self);
}
static void select_disk(DISK *self) {
    select_drive(self->bus, self->drive_id);
}
static void set_features_param(BUS *self, uint16_t data) {
    io_out8(self, IOREG_FEATURES, data);
}
static void set_count_param(BUS *self, uint16_t data) {
    io_out8(self, IOREG_SECTORCOUNT, data);
}
static void set_lba_param(BUS *self, uint32_t data) {
    io_out8(self, IOREG_LBA_LO, data);
    io_out8(self, IOREG_LBA_MID, data >> 8);
    io_out8(self, IOREG_LBA_HI, data >> 16);
    uint8_t regvalue = io_in8(self, IOREG_DRIVE_AND_HEAD);
    regvalue = (regvalue & ~0x0fU) | ((data >> 24) & 0x0fU);
    io_out8(self, IOREG_DRIVE_AND_HEAD, regvalue);
}
static void set_device_param(BUS *self, uint8_t data) {
    uint8_t regvalue = io_in8(self, IOREG_DRIVE_AND_HEAD);
    /*
     * Note that we preserve lower 3-bit, which contains upper 4-bit of LBA.
     * (ACS-3 calls these bits as "reserved", and maybe this is the reason?)
     */
    regvalue = (data & ~0x0fU) | (regvalue & 0x0fU);
    io_out8(self, IOREG_DRIVE_AND_HEAD, regvalue);
}
static uint32_t get_lba_output(BUS *self) {
    uint32_t lba_lo = io_in8(self, IOREG_LBA_LO);
    uint32_t lba_mid = io_in8(self, IOREG_LBA_MID);
    uint32_t lba_hi = io_in8(self, IOREG_LBA_HI);
    uint32_t lba_top4bit = io_in8(self, IOREG_DRIVE_AND_HEAD) & 0x0F;
    return (lba_top4bit << 24) | (lba_hi << 16) | (lba_mid << 8) | lba_lo;
}

static void issue_cmd(BUS *self, ATA_CMD cmd) {
    io_out8(self, IOREG_COMMAND, cmd);
}
static bool get_irq_flag(BUS *self) {
    return self->got_irq;
}
static void clear_irq_flag(BUS *self) {
    self->got_irq = false;
}
static void read_data(struct ata_data_buf *out, BUS *self) {
    io_in16_rep(self, IOREG_DATA, out->data, sizeof(out->data) / sizeof(*out->data));
}
static void write_data(BUS *self, struct ata_data_buf *buffer) {
    for (size_t i = 0; i < 256; i++) {
        io_out16(self, IOREG_DATA, buffer->data[i]);
        iodelay();
    }
}

static krnl::RESULT register_disk(DISK *disk);
static krnl::RESULT init_controller(uint16_t io_base, uint16_t ctrl_base, uint8_t irq, size_t channel_index) {
    krnl::RESULT result = krnl::RESULT_OK;
    uint8_t bus_status;
    BUS *bus = new (NOTHROW) BUS;
    if (bus == NULL) {
        result = krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
        goto fail;
    }
    bus->got_irq = false;
    bus->io_iobase = io_base;
    bus->ctrl_iobase = ctrl_base;
    bus->last_selected_drive = -1;

    bus_status = read_status(bus);
    if ((bus_status & 0x7f) == 0x7f) {
        bus_printf(bus, "seems to be floating(got status byte %#x)\n", bus_status);
        result = krnl::RESULT_ERR_IO;
        goto fail;
    }
    /* Prepare to receive IRQs ************************************************/
    s_buses[channel_index] = bus;
    u::syscall::pic_unmask_irq(irq);
    reset_bus(bus);
    /* Some systems seem to fire IRQ after reset. *****************************/
    for (uint8_t i = 0; i < 255; i++) {
        if (bus->got_irq) {
            bus->got_irq = false;
            break;
        }
        iodelay();
    }
    bus_printf(bus, "probing the bus\n");
    for (int8_t drive = 0; drive < 2; drive++) {
        select_drive(bus, drive);
        DISK *disk = new (NOTHROW) DISK;
        if (disk == NULL) {
            drive_printf(bus, drive, "not enough memory to register disk\n");
            continue;
        }
        disk->drive_id = drive;
        disk->block_size = 512;
        disk->bus = bus;
        disk->supports_flush_cache = false;
        krnl::RESULT res = register_disk(disk);
        if (res != krnl::RESULT_OK) {
            drive_printf(bus, drive, "failed to initialize disk (error %x: %s)\n", (unsigned)res, krnl::strerror(res));
            delete disk;
            continue;
        }
        drive_printf(bus, drive, "disk registered\n");
    }
    bus_printf(bus, "bus probing complete\n");
    goto out;
fail:
    delete bus;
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

static void handle_irq(BUS *bus) {
    bus->got_irq = true;
    io_in8(bus, IOREG_STATUS);
}

void u::disk_ata::init(void) {
    krnl::RESULT res = init_controller(CHANNEL0_IO_BASE, CHANNEL0_CTRL_BASE, CHANNEL0_IRQ, 0);
    if (res != krnl::RESULT_OK) {
        tb_printf("disk_ata: [channel0] failed to initialize (error %x: %s)\n", (unsigned)res, krnl::strerror(res));
    }
    res = init_controller(CHANNEL1_IO_BASE, CHANNEL1_CTRL_BASE, CHANNEL1_IRQ, 1);
    if (res != krnl::RESULT_OK) {
        tb_printf("disk_ata: [channel1] failed to initialize (error %x: %s)\n", (unsigned)res, krnl::strerror(res));
    }
}
void u::disk_ata::check_and_handle_irqs(void) {
    uint32_t irq_mask = (1U << CHANNEL0_IRQ) | (1U << CHANNEL1_IRQ);
    uint32_t pending_irqs = u::syscall::pic_poll_irq(irq_mask);
    if (pending_irqs == 0) {
        return;
    }
    if (s_buses[0] != NULL && (pending_irqs & (1 << CHANNEL0_IRQ))) {
        handle_irq(s_buses[0]);
    }
    if (s_buses[1] != NULL && (pending_irqs & (1 << CHANNEL1_IRQ))) {
        handle_irq(s_buses[1]);
    }
}
/******************************************************************************/

#define TIMEOUT 5000
#define MAX_RETRIES 3

static krnl::RESULT wait_irq(DISK *disk) {
    enum { STATUS_POLL_PERIOD = 10 };
    krnl::RESULT res;
    uint64_t start_time = u::syscall::ticktime_load();
    uint64_t last_check_time = 0;
    bool ok = false;
    while ((u::syscall::ticktime_load() - start_time) < TIMEOUT) {
        u::disk_ata::check_and_handle_irqs();
        if (STATUS_POLL_PERIOD <= (u::syscall::ticktime_load() - last_check_time)) {
            uint8_t diskstatus = read_status(disk->bus);
            if (diskstatus & (ATA_STATUSFLAG_ERR | ATA_STATUSFLAG_DF)) {
                res = krnl::RESULT_ERR_IO;
                goto out;
            }
            last_check_time = u::syscall::ticktime_load();
        }
        if (get_irq_flag(disk->bus)) {
            clear_irq_flag(disk->bus);
            ok = true;
            break;
        }
    }
    if (!ok) {
        res = krnl::RESULT_ERR_IO;
        goto out;
    }
    res = krnl::RESULT_OK;
out:
    return res;
}

static krnl::RESULT wait_busy_clear(DISK *disk) {
    krnl::RESULT res;
    uint64_t starttime = u::syscall::ticktime_load();
    bool ok = false;
    while ((u::syscall::ticktime_load() - starttime) < TIMEOUT) {
        uint8_t diskstatus = read_status(disk->bus);
        if (diskstatus & (ATA_STATUSFLAG_ERR | ATA_STATUSFLAG_DF)) {
            res = krnl::RESULT_ERR_IO;
            goto out;
        }
        if (!(diskstatus & ATA_STATUSFLAG_BSY)) {
            ok = true;
            break;
        }
    }
    if (!ok) {
        res = krnl::RESULT_ERR_IO;
        goto out;
    }
    res = krnl::RESULT_OK;
    goto out;
out:
    return res;
}

static krnl::RESULT wait_busy_clear_irq(DISK *disk) {
    krnl::RESULT res;
    while (1) {
        res = wait_irq(disk);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        if (!(read_status(disk->bus) & ATA_STATUSFLAG_BSY)) {
            break;
        }
    }
    goto out;
out:
    return res;
}

static krnl::RESULT wait_drq_set(DISK *disk) {
    krnl::RESULT res;
    uint64_t starttime = u::syscall::ticktime_load();
    bool ok = false;
    while ((u::syscall::ticktime_load() - starttime) < TIMEOUT) {
        uint8_t diskstatus = read_status(disk->bus);
        if (diskstatus & (ATA_STATUSFLAG_ERR | ATA_STATUSFLAG_DF)) {
            res = krnl::RESULT_ERR_IO;
            goto out;
        }
        if (diskstatus & ATA_STATUSFLAG_DRQ) {
            ok = true;
            break;
        }
    }
    if (!ok) {
        res = krnl::RESULT_ERR_IO;
        goto out;
    }
    res = krnl::RESULT_OK;
    goto out;
out:
    return res;
}

static void extract_string_from_identify_data(uint8_t *dest, struct ata_data_buf *raw_data, size_t start_offset, size_t endoffset) {
    for (size_t i = start_offset; i <= endoffset; i++) {
        dest[(i - start_offset) * 2] = raw_data->data[i] >> 8;
        dest[(i - start_offset) * 2 + 1] = raw_data->data[i];
    }
}

struct IDENTIFY_RESULT {
    uint8_t serial[41];
    uint8_t firmware[9];
    uint8_t modelnum[41];
    bool supports_flush_cache;
};

static krnl::RESULT identify_device(IDENTIFY_RESULT *out, DISK *disk) {
    krnl::RESULT res;
    bool ok;
    uint64_t start_time;

    select_disk(disk);
    set_lba_param(disk->bus, 0);
    issue_cmd(disk->bus, ATA_CMD_IDENTIFY_DEVICE);
    uint8_t diskstatus = read_status(disk->bus);
    if (diskstatus == 0) {
        /* Disk is not there */
        res = krnl::RESULT_ERR_IO;
        goto out;
    }
    res = wait_busy_clear_irq(disk);
    if (res != krnl::RESULT_OK) {
        goto out;
    }

    /*
     * Wait for DRQ. waitdrqset() isn't used, because we also check LBA outputs
     * while waiting.
     */
    start_time = u::syscall::ticktime_load();
    ok = false;
    while ((u::syscall::ticktime_load() - start_time) < TIMEOUT) {
        uint32_t lba = get_lba_output(disk->bus);
        if ((lba & 0xffff00U) != 0) {
            /* Not an ATA device */
            res = krnl::RESULT_ERR_IO;
            goto out;
        }
        uint8_t diskstatus = read_status(disk->bus);
        if (diskstatus & (ATA_STATUSFLAG_ERR | ATA_STATUSFLAG_DF)) {
            res = krnl::RESULT_ERR_IO;
            goto out;
        }
        if (diskstatus & ATA_STATUSFLAG_DRQ) {
            ok = true;
            break;
        }
    }
    if (!ok) {
        res = krnl::RESULT_ERR_IO;
        goto out;
    }
    struct ata_data_buf buffer;
    read_data(&buffer, disk->bus);
    tb::memory::set(out, 0, sizeof(*out));
    extract_string_from_identify_data(out->serial, &buffer, 10, 19);
    extract_string_from_identify_data(out->firmware, &buffer, 23, 26);
    extract_string_from_identify_data(out->modelnum, &buffer, 27, 46);
    out->supports_flush_cache = (buffer.data[83] & 0xc000) == 0x4000 && (buffer.data[83] & 0x1000) != 0;
    goto out;
out:
    return res;
}

static krnl::RESULT flush_cache(DISK *disk) {
    krnl::RESULT res;
    select_disk(disk);
    issue_cmd(disk->bus, ATA_CMD_FLUSH_CACHE);
    res = wait_busy_clear(disk);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    goto out;
out:
    return res;
}
static krnl::RESULT try_write_pio(DISK *disk, uint8_t const *src_buf, size_t sector_count) {
    krnl::RESULT res;
    issue_cmd(disk->bus, ATA_CMD_WRITE_SECTORS);
    for (size_t sector = 0; sector < sector_count; sector++) {
        struct ata_data_buf buffer;
        res = wait_busy_clear(disk);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        res = wait_drq_set(disk);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        for (size_t i = 0; i < 256; i++) {
            buffer.data[i] = ((uint32_t)src_buf[1] << 8) | src_buf[0];
            src_buf += 2;
        }
        write_data(disk->bus, &buffer);
        res = wait_busy_clear_irq(disk);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
    }
out:
    return res;
}
static krnl::RESULT try_write(DISK *disk, uint8_t const *src_buf, uint32_t lba, size_t sector_count) {
    krnl::RESULT res;
    select_disk(disk);
    set_features_param(disk->bus, 0);
    if (sector_count == ATA_MAX_SECTORS_PER_TRANSFER) {
        set_count_param(disk->bus, 0);
    } else {
        set_count_param(disk->bus, sector_count);
    }
    set_lba_param(disk->bus, lba);
    res = try_write_pio(disk, src_buf, sector_count);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    res = wait_busy_clear(disk);
    if (res != krnl::RESULT_OK) {
        drive_printf(disk->bus, disk->drive_id, "failed to wait for write to finish\n");
        goto out;
    }
    if (!disk->supports_flush_cache) {
        res = krnl::RESULT_OK;
        goto out;
    }
    res = flush_cache(disk);
    if (res != krnl::RESULT_OK) {
        drive_printf(disk->bus, disk->drive_id, "disk flush failed after writing\n");
        goto out;
    }
out:
    return res;
}
krnl::RESULT DISK::write(void const *buf, u::disk::LBA lba, size_t sector_count) {
    if (sector_count == 0) {
        return krnl::RESULT_OK;
    }
    krnl::RESULT res;
    size_t remaining_sector_count = sector_count;
    uint32_t current_lba = lba;
    uint8_t const *src_buf = static_cast<uint8_t const *>(buf);

    while (remaining_sector_count > 0) {
        for (int try_cnt = 0;; try_cnt++) {
            size_t current_sector_count = remaining_sector_count;
            if (ATA_MAX_SECTORS_PER_TRANSFER < remaining_sector_count) {
                current_sector_count = ATA_MAX_SECTORS_PER_TRANSFER;
            }
            res = try_write(this, src_buf, current_lba, current_sector_count);
            if (res != krnl::RESULT_OK) {
                goto try_failed;
            }
            remaining_sector_count -= current_sector_count;
            current_lba += current_sector_count;
            src_buf += current_sector_count * ATA_SECTOR_SIZE;
            break;
        try_failed:
            if (try_cnt == MAX_RETRIES) {
                goto out;
            }
            drive_printf(this->bus, this->drive_id, "error %x occured (try_cnt %u/%u)\n", (unsigned)res, try_cnt + 1, MAX_RETRIES);
        }
    }
    res = krnl::RESULT_OK;
    goto out;
out:
    return res;
}
void DISK::printf(char const *fmt, ...) {
    va_list ap;

    va_start(ap, fmt);
    drive_vprintf(this->bus, this->drive_id, fmt, ap);
    va_end(ap);
}
static krnl::RESULT try_read_pio(DISK *disk, uint8_t *destbuf, size_t sector_count) {
    krnl::RESULT res;
    issue_cmd(disk->bus, ATA_CMD_READ_SECTORS);
    for (size_t sector = 0; sector < sector_count; sector++) {
        struct ata_data_buf buffer;
        res = wait_busy_clear_irq(disk);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        res = wait_drq_set(disk);
        if (res != krnl::RESULT_OK) {
            goto out;
        }
        read_data(&buffer, disk->bus);
        for (size_t i = 0; i < 256; i++) {
            *(destbuf++) = buffer.data[i];
            *(destbuf++) = buffer.data[i] >> 8;
        }
    }
out:
    return res;
}
static krnl::RESULT try_read(DISK *disk, uint8_t *destbuf, uint32_t lba, size_t sector_count) {
    krnl::RESULT res;
    select_disk(disk);
    set_features_param(disk->bus, 0);
    if (sector_count == ATA_MAX_SECTORS_PER_TRANSFER) {
        set_count_param(disk->bus, 0);
    } else {
        set_count_param(disk->bus, sector_count);
    }
    set_lba_param(disk->bus, lba);
    res = try_read_pio(disk, destbuf, sector_count);
    return res;
}
krnl::RESULT DISK::read(void *buf, u::disk::LBA lba, size_t sector_count) {
    if (sector_count == 0) {
        return krnl::RESULT_OK;
    }
    krnl::RESULT res;
    size_t remaining_sector_count = sector_count;
    uint32_t current_lba = lba;
    uint8_t *dest_buf = static_cast<uint8_t *>(buf);

    while (remaining_sector_count > 0) {
        for (int try_cnt = 0;; try_cnt++) {
            size_t current_sector_count = remaining_sector_count;
            if (ATA_MAX_SECTORS_PER_TRANSFER < remaining_sector_count) {
                current_sector_count = ATA_MAX_SECTORS_PER_TRANSFER;
            }
            res = try_read(this, dest_buf, current_lba, current_sector_count);
            if (res != krnl::RESULT_OK) {
                goto try_failed;
            }
            remaining_sector_count -= current_sector_count;
            current_lba += current_sector_count;
            dest_buf += current_sector_count * ATA_SECTOR_SIZE;
            break;
        try_failed:
            if (try_cnt == MAX_RETRIES) {
                goto out;
            }
            drive_printf(this->bus, this->drive_id, "error %x occured (try_cnt %u/%u)\n", (unsigned)res, try_cnt + 1, MAX_RETRIES);
        }
    }
    res = krnl::RESULT_OK;
    goto out;
out:
    return res;
}

static krnl::RESULT register_disk(DISK *disk) {
    krnl::RESULT res;
    IDENTIFY_RESULT result;
    res = identify_device(&result, disk);
    if (res != krnl::RESULT_OK) {
        goto fail;
    }
    disk->supports_flush_cache = result.supports_flush_cache;
    res = u::disk::register_disk(disk);
    if (res != krnl::RESULT_OK) {
        goto fail;
    }
    drive_printf(disk->bus, disk->drive_id, "   model: %s\n", result.modelnum);
    drive_printf(disk->bus, disk->drive_id, "firmware: %s\n", result.firmware);
    drive_printf(disk->bus, disk->drive_id, "  serial: %s\n", result.serial);
    goto out;
fail:
out:
    return res;
}

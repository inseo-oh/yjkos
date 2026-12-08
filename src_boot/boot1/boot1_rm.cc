/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "boot1_rm.hh"
#include "boot1.hh"
#include "serial.hh"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct __attribute__((packed)) BPB {
    char oem_id[8];
    uint16_t bytes_per_sector;
    uint8_t sectors_per_cluster;
    uint16_t reserved_sectors;
    uint8_t num_of_fats;
    uint16_t root_dir_entries;
    uint16_t total_sectors;
    uint8_t media_descriptor;
    uint16_t sectors_per_fat;
    uint16_t sectors_per_track;
    uint16_t num_of_heads;
    uint32_t hidden_sectors;
    uint32_t large_sectors;
};

struct __attribute__((packed)) FAT_DIRENT {
    char file_name[11];
    uint8_t attributes;
    uint8_t reserved0;
    uint8_t creation_time_tenths;
    uint16_t creation_time;
    uint16_t creation_date;
    uint16_t last_accessed_date;
    uint16_t reserved1; /* NOTE: cluster_number_high on FAT32 */
    uint16_t last_modified_time;
    uint16_t last_modified_date;
    uint16_t cluster_number; /* NOTE: cluster_number_low on FAT32 */
    uint32_t size_in_bytes;
};

BPB boot_bpb;
FAT_DIRENT boot_root_dir[16];
uint8_t boot_fat[4608]; /* FIXME: This is hard-coded for 1.44MB floppy */

static bool read_sector(uint8_t drive, uint32_t lba, void *buf) {
    uint32_t spt = boot_bpb.sectors_per_track;
    uint32_t heads = boot_bpb.num_of_heads;

    /* Convert LBA to CHS */
    uint32_t cylinder = lba / (spt * heads);
    uint32_t head = (lba / spt) % heads;
    uint32_t sector = (lba % spt) + 1;

    /* Cyliner 10-bit + Sector 6-bit  */
    uint16_t cx = ((cylinder & 0xff) << 8) | ((cylinder & 0x300) >> 2) | sector;

    uint16_t dx = (head << 8) | drive;
    uint16_t ax = 0x0201;
    uint8_t failed;

    __asm__ volatile(
        "int $0x13\n"
        "setc %0"
        : "=qm"(failed), "+a"(ax), "+c"(cx), "+d"(dx)
        : "b"((uint16_t)(uintptr_t)buf)
        : "cc", "memory");

    return !failed;
}

/* The same as kernel's pmemcpy_out, but written for segmentation instead of virtual addressing */
static void pmemcpy_out(uint32_t dest, const void *src, uint16_t size) {
    uint16_t dest_segment = dest >> 4;
    uint16_t dest_offset = dest & 0xf;

    __asm__ volatile(
        "pushw %%es\n"
        "movw %w3, %%es\n"
        "cld\n"
        "rep movsb\n"
        "popw %%es"
        : "+S"(src), "+D"(dest_offset), "+c"(size)
        : "r"(dest_segment)
        : "memory", "cc");
}

static bool bytes_equal(uint8_t const *left, uint8_t const *right, size_t size) {
    size_t i;
    for (i = 0; i < size; i++) {
        if (left[i] != right[i]) {
            return false;
        }
    }
    return true;
}

static uint32_t detect_memory_size(uint32_t *size_kb) {
    uint16_t ax = 0x8800;
    uint8_t failed;

    __asm__ volatile(
        "int $0x15\n"
        "setc %0"
        : "=qm"(failed), "+a"(ax)
        :
        : "cc", "memory");

    if (failed)
        return false;

    *size_kb = (uint32_t)ax * 1024;
    return true;
}

static void print(char const *string);

static bool a20_is_enabled(void) {
    uint8_t enabled;
    __asm__ volatile(
        "pushw %%es\n"
        "pushl %%ebx\n"
        "pushl %%edx\n"
        /* 0x07c0:0 and 0xffff:0x7c10 address 0x7c00 and 0x107c00. */
        "movw $0x07c0, %%ax\n"
        "movw %%ax, %%es\n"
        "movl %%es:0, %%edx\n"
        "movw $0xffff, %%ax\n"
        "movw %%ax, %%es\n"
        "movl %%es:0x7c10, %%ebx\n"
        "movw $0x07c0, %%ax\n"
        "movw %%ax, %%es\n"
        "movl $0x87654321, %%es:0\n"
        "movw $0xffff, %%ax\n"
        "movw %%ax, %%es\n"
        "movl $0x13572468, %%es:0x7c10\n"
        "movw $0x07c0, %%ax\n"
        "movw %%ax, %%es\n"
        "cmpl $0x87654321, %%es:0\n"
        "sete %0\n"
        /* Restore the high address first, then the low address. */
        "movw $0xffff, %%ax\n"
        "movw %%ax, %%es\n"
        "movl %%ebx, %%es:0x7c10\n"
        "movw $0x07c0, %%ax\n"
        "movw %%ax, %%es\n"
        "movl %%edx, %%es:0\n"
        "popl %%edx\n"
        "popl %%ebx\n"
        "popw %%es"
        : "=m"(enabled)
        :
        : "eax", "cc", "memory");
    return enabled != 0;
}

static void send_kbc_command(int cmd) {
    while ((io_in8(0x64) & 0x2) != 0) {
    }
    io_out8(0x64, cmd);
}

static int kbc_recv_data(void) {
    while ((io_in8(0x64) & 0x1) == 0) {
    }
    return io_in8(0x60);
}

static void kbc_discard_pending_data(void) {
    /* The BIOS may have left a scan code in the output buffer. */
    while ((io_in8(0x64) & 0x1) != 0) {
        (void)io_in8(0x60);
    }
}

static void kbc_send_data(int data) {
    while ((io_in8(0x64) & 0x2) != 0) {
    }
    io_out8(0x60, data);
}

static void enable_a20(void) {
    print("[....] Test and enable A20...");
    /* Keep the BIOS keyboard IRQ handler from consuming the 8042 response. */
    __asm__ volatile("pushf\n cli" ::: "memory");
    while (!a20_is_enabled()) {
        /* Enable the keyboard controller output port's A20 bit. */
        send_kbc_command(0xad); /* Disable keyboard interface */
        kbc_discard_pending_data();
        send_kbc_command(0xd0); /* Read output port */
        unsigned old = kbc_recv_data();
        send_kbc_command(0xd1); /* Write output port */
        kbc_send_data(old | 0x02);
        send_kbc_command(0xae); /* Enable keyboard interface */
    }
    __asm__ volatile("popf" ::: "cc", "memory");
    print(" \r[DONE]\n");
}

enum { SERIAL_BAUD_RATE = 115200 };
static SERIAL s_serial;

static void print(char const *string) {
    while (*string != '\0') {
        serial_write_byte(&s_serial, *string);
        string++;
    }
}

static char loading_chars[] = {'|', '/', '-', '\\'};
static int loading_char_idx = 0;
static void print_loading_indicator(void) {
    serial_write_byte(&s_serial, loading_chars[loading_char_idx]);
    print("\b");
    loading_char_idx++;
    loading_char_idx %= sizeof(loading_chars) / sizeof(*loading_chars);
}

static const char kernel_file_name[] = "YJKERNELSYS" /* YJKERNEL.SYS */;
extern "C" void boot1_main(void) {
    serial_init(&s_serial, SERIAL_BAUD_RATE);
    print("\033[0m\033[?7h"); /* Reset attributes, and enable line-wrapping (Either QEMU or GRUB seems to disable this) */
    print("\nYJK Operating System second-stage boot-loader\n");
    print("Copyright (c) 2026, Oh Inseo\n\n");

    /* Find kernel file *******************************************************/
    print("[....] Looking for file YJKERNEL.SYS on first sector of root directory...");
    FAT_DIRENT *kernel_file_ent = NULL;
    for (int i = 0; i < 16; i++) {
        print_loading_indicator();
        if (bytes_equal((uint8_t const *)boot_root_dir[i].file_name, (uint8_t const *)kernel_file_name, sizeof(boot_root_dir[i].file_name))) {
            kernel_file_ent = &boot_root_dir[i];
            break;
        }
    }
    print(" \r");
    if (kernel_file_ent == NULL) {
        print("[FAIL]\n");
        while (1) {
        }
    }
    print("[ OK ]\n");

    /* On FAT12, root directory is placed right after the FAT */
    uint32_t root_dir_lba = (boot_bpb.num_of_fats * boot_bpb.sectors_per_fat) + boot_bpb.reserved_sectors;
    uint32_t root_dir_sectors = (boot_bpb.root_dir_entries * 32 + boot_bpb.bytes_per_sector - 1) / boot_bpb.bytes_per_sector;
    uint32_t data_lba = root_dir_lba + root_dir_sectors;
    uint32_t cluster = kernel_file_ent->cluster_number;
    uint32_t dest = 0x20000;

    print("[....] Reading kernel...");
    while (1) {
        static uint8_t s_sector_buf[512];
        uint32_t cluster_lba = data_lba + (cluster - 2) * boot_bpb.sectors_per_cluster;

        /* Read from disk */
        /* TODO: Use actual drive number, not 0(floppy drive) */
        if (!read_sector(0, cluster_lba, s_sector_buf)) {
            print(" \r[FAIL]\n");
            while (1) {
            }
        }
        pmemcpy_out(dest, s_sector_buf, 512);
        dest += 512;
        print_loading_indicator();

        /* Calculate next cluster **********************************************/
        uint32_t fat_offset = cluster + (cluster / 2);
        uint16_t entry = (uint16_t)boot_fat[fat_offset] | ((uint16_t)boot_fat[fat_offset + 1] << 8);

        if (cluster & 0x1) {
            entry >>= 4;
        } else {
            entry &= 0xfff;
        }
        if (0xff8 <= entry) {
            break;
        }
        cluster = entry;
    }
    print(" \r[ OK ]\n");

    /* Detect memory size *****************************************************/
    print("[....] Detect memory size...");
    uint32_t mem_size;
    if (!detect_memory_size(&mem_size)) {
        print(" \r[FAIL]\n");
        mem_size = 0;
    } else {
        print(" \r[ OK ]\n");
    }

    /* Enable A20 while still in real mode. */
    enable_a20();

    /* Prepare 32-bit transition **********************************************/
    gdt_init();
    gdt_load();

    /* Jump to 32-bit code ****************************************************/
    print("Enter 32-bit mode...\n");
    enter_pm(kernel_file_ent->size_in_bytes, mem_size);
    while (1) {
    }
}

/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "boot1_rm.hh"
#include "boot1.hh"
#include "serial.hh"
#include <elf.h>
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

static const uint16_t RM_DATA_SEGMENT = 0x0050;
static const uint32_t KERNEL_PHYSICAL_MIN = 0x10000;
static const uint32_t DISK_SECTOR_SIZE = 512;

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

static void memcpy_seg(uint16_t dest_segment, uint16_t dest_offset, uint16_t src_segment, uint16_t src_offset, uint32_t size) {
    uint32_t dest_index = dest_offset;
    uint32_t src_index = src_offset;
    while (size != 0) {
        uint32_t chunk = size;
        uint32_t dest_available = 0x10000U - dest_index;
        uint32_t src_available = 0x10000U - src_index;
        if (chunk > dest_available) {
            chunk = dest_available;
        }
        if (chunk > src_available) {
            chunk = src_available;
        }
        uint32_t copied = chunk;
        uint32_t src_ptr = src_index;
        uint32_t dest_ptr = dest_index;

        __asm__ volatile(
            "pushw %%es\n"
            "pushw %%fs\n"
            "movw %w3, %%ax\n"
            "movw %%ax, %%es\n"
            "movw %w4, %%ax\n"
            "movw %%ax, %%fs\n"
            "cld\n"
            "rep movsb %%fs:(%%esi), %%es:(%%edi)\n"
            "popw %%fs\n"
            "popw %%es"
            : "+S"(src_ptr), "+D"(dest_ptr), "+c"(chunk)
            : "r"(dest_segment), "r"(src_segment)
            : "eax", "memory", "cc");

        size -= copied;
        src_index += copied;
        dest_index += copied;
        if (src_index == 0x10000) {
            src_index = 0;
            src_segment += 0x1000;
        }
        if (dest_index == 0x10000) {
            dest_index = 0;
            dest_segment += 0x1000;
        }
    }
}
static void pmemcpy_out(uint32_t dest, const void *src, uint16_t size) {
    memcpy_seg((uint16_t)(dest >> 4), (uint16_t)(dest & 0xf), RM_DATA_SEGMENT, (uint16_t)(uintptr_t)src, size);
}
static void pmemcpy_in(void *dest, uint32_t src, uint32_t size) {
    uint32_t src_segment = src >> 4;
    uint32_t src_offset = src & 0xf;
    if (src_segment > 0xffff) {
        src_segment = 0xffff;
        src_offset = src - 0xffff0;
    }
    memcpy_seg(RM_DATA_SEGMENT, (uint16_t)(uintptr_t)dest, (uint16_t)src_segment, (uint16_t)src_offset, size);
}
static void pmemcpy(uint32_t dest, uint32_t src, uint32_t size) {
    uint32_t dest_segment = dest >> 4;
    uint32_t dest_offset = dest & 0xf;
    uint32_t src_segment = src >> 4;
    uint32_t src_offset = src & 0xf;
    if (dest_segment > 0xffff) {
        dest_segment = 0xffff;
        dest_offset = dest - 0xffff0;
    }
    if (src_segment > 0xffff) {
        src_segment = 0xffff;
        src_offset = src - 0xffff0;
    }
    memcpy_seg((uint16_t)dest_segment, (uint16_t)dest_offset, (uint16_t)src_segment, (uint16_t)src_offset, size);
}
static void pmemset_zero(uint32_t dest, uint32_t size) {
    uint32_t dest_segment = dest >> 4;
    uint32_t dest_index = dest & 0xf;
    if (dest_segment > 0xffff) {
        dest_segment = 0xffff;
        dest_index = dest - 0xffff0;
    }
    while (size != 0) {
        uint32_t chunk = size;
        uint32_t available = 0x10000U - dest_index;
        if (chunk > available) {
            chunk = available;
        }
        uint32_t cleared = chunk;
        uint32_t dest_ptr = dest_index;
        __asm__ volatile(
            "pushw %%es\n"
            "movw %w2, %%ax\n"
            "movw %%ax, %%es\n"
            "xorl %%eax, %%eax\n"
            "cld\n"
            "rep stosb %%al, %%es:(%%edi)\n"
            "popw %%es"
            : "+D"(dest_ptr), "+c"(chunk)
            : "r"((uint16_t)dest_segment)
            : "eax", "memory", "cc");
        size -= cleared;
        dest_index += cleared;
        if (dest_index == 0x10000) {
            dest_index = 0;
            dest_segment += 0x1000;
        }
    }
}

static bool load_kernel_elf(uint32_t program_size, uint32_t kernel_file_physical, uint32_t conventional_memory_top, uint32_t *entrypoint) {
    Elf32_Ehdr header;
    pmemcpy_in(&header, kernel_file_physical, sizeof(header));
    if (header.e_ident[EI_MAG0] != ELFMAG0 ||
        header.e_ident[EI_MAG1] != ELFMAG1 ||
        header.e_ident[EI_MAG2] != ELFMAG2 ||
        header.e_ident[EI_MAG3] != ELFMAG3 ||
        header.e_ident[EI_CLASS] != ELFCLASS32 ||
        header.e_ident[EI_DATA] != ELFDATA2LSB ||
        header.e_machine != EM_386 ||
        header.e_phentsize != sizeof(Elf32_Phdr)) {
        return false;
    }

    uint32_t ph_table_size = (uint32_t)header.e_phnum * header.e_phentsize;
    if (header.e_phoff > program_size || ph_table_size > program_size - header.e_phoff) {
        return false;
    }

    for (uint32_t i = 0; i < header.e_phnum; ++i) {
        Elf32_Phdr ph;
        uint32_t ph_addr = kernel_file_physical + header.e_phoff + i * header.e_phentsize;
        pmemcpy_in(&ph, ph_addr, sizeof(ph));
        if (ph.p_type != PT_LOAD) {
            continue;
        }
        if (ph.p_filesz > ph.p_memsz || ph.p_offset > program_size ||
            ph.p_filesz > program_size - ph.p_offset || ph.p_paddr > conventional_memory_top ||
            ph.p_memsz > conventional_memory_top - ph.p_paddr || ph.p_paddr < KERNEL_PHYSICAL_MIN ||
            ph.p_paddr + ph.p_memsz > kernel_file_physical) {
            return false;
        }
        pmemcpy(ph.p_paddr, kernel_file_physical + ph.p_offset, ph.p_filesz);
        pmemset_zero(ph.p_paddr + ph.p_filesz, ph.p_memsz - ph.p_filesz);
    }

    *entrypoint = header.e_entry;
    return true;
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

static uint32_t detect_conventional_memory_top(void) {
    uint16_t memory_size_kb = 0;
    __asm__ volatile("int $0x12" : "+a"(memory_size_kb)::"cc", "memory");
    return (uint32_t)memory_size_kb * 1024;
}
static uint32_t detect_extended_memory_size(uint32_t *size_kb) {
    uint16_t ax = 0x8800;
    uint8_t failed;

    __asm__ volatile(
        "int $0x15\n"
        "setc %0"
        : "=qm"(failed), "+a"(ax)::"cc", "memory");

    if (failed) {
        return false;
    }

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

    print("[....] Detect conventional memory...");
    uint32_t conventional_memory_top = detect_conventional_memory_top();
    print(" \r[ OK ]\n");

    /* On FAT12, root directory is placed right after the FAT */
    uint32_t root_dir_lba = (boot_bpb.num_of_fats * boot_bpb.sectors_per_fat) + boot_bpb.reserved_sectors;
    uint32_t root_dir_sectors = (boot_bpb.root_dir_entries * 32 + boot_bpb.bytes_per_sector - 1) / boot_bpb.bytes_per_sector;
    uint32_t data_lba = root_dir_lba + root_dir_sectors;
    uint32_t cluster = kernel_file_ent->cluster_number;
    print("[....] Reading kernel...");
    if (kernel_file_ent->size_in_bytes > UINT32_MAX - (DISK_SECTOR_SIZE - 1)) {
        print("[FAIL]\nKernel file is too large\n");
        while (1) {
        }
    }
    uint32_t staging_size = (kernel_file_ent->size_in_bytes + DISK_SECTOR_SIZE - 1) & ~(DISK_SECTOR_SIZE - 1);
    if (staging_size > conventional_memory_top || conventional_memory_top - staging_size < KERNEL_PHYSICAL_MIN) {
        print("[FAIL]\nKernel does not fit in conventional memory\n");
        while (1) {
        }
    }
    uint32_t kernel_file_physical = conventional_memory_top - staging_size;
    uint32_t dest = kernel_file_physical;
    while (1) {
        static uint8_t s_sector_buf[DISK_SECTOR_SIZE];
        if (dest > conventional_memory_top || conventional_memory_top - dest < sizeof(s_sector_buf)) {
            print(" \r[FAIL]\nKernel staging overlaps reserved low memory\n");
            while (1) {
            }
        }
        uint32_t cluster_lba = data_lba + (cluster - 2) * boot_bpb.sectors_per_cluster;

        /* Read from disk */
        /* TODO: Use actual drive number, not 0(floppy drive) */
        if (!read_sector(0, cluster_lba, s_sector_buf)) {
            print(" \r[FAIL]\nDisk read error\n");
            while (1) {
            }
        }
        pmemcpy_out(dest, s_sector_buf, DISK_SECTOR_SIZE);
        dest += DISK_SECTOR_SIZE;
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
    print("[....] Detect extended memory...");
    uint32_t mem_size;
    if (!detect_extended_memory_size(&mem_size)) {
        print(" \r[FAIL]\n");
        mem_size = 0;
    } else {
        print(" \r[ OK ]\n");
    }

    /* Enable A20 while still in real mode. */
    enable_a20();

    /* Load the kernel before leaving real mode. */
    print("[....] Load ELF image...");
    uint32_t entrypoint;
    if (!load_kernel_elf(kernel_file_ent->size_in_bytes, kernel_file_physical, conventional_memory_top, &entrypoint)) {
        print(" \r[FAIL]\n");
        while (1) {
        }
    }
    print(" \r[DONE]\n");

    /* Prepare 32-bit transition **********************************************/
    gdt_init();
    gdt_load();

    /* Jump to 32-bit code ****************************************************/
    print("Enter 32-bit mode...\n");
    enter_pm(entrypoint, mem_size, conventional_memory_top);
    while (1) {
    }
}

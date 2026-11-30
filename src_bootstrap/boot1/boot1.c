/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "boot1.h"
#include <stddef.h>
#include <stdint.h>
#include <toolbox.h>

#define SERIAL_BAUD_RATE 115200

static SERIAL s_serial;

typedef struct __attribute__((packed)) {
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
} BPB;
BPB boot_bpb;

void boot1_main(void) {
    serial_init(&s_serial, SERIAL_BAUD_RATE);
    tb_printf("\033[?7h"); /* Enable line-wrapping (Either QEMU or GRUB seems to disable this) */
    tb_printf("\033[0m");  /* Reset attributes */

    tb_printf("YJK Operating System\n");
    tb_printf("Copyright (c) 2026, Oh Inseo\n");
    tb_printf("%d\n", boot_bpb.bytes_per_sector);
    while (1) {
    }
}

/* for tb_printf */
void _putchar(char character) {
    serial_write_byte(&s_serial, character);
}

/* io *********************************************************************/

void io_out8(PORT_ADDR port, uint8_t value) {
    __asm__ volatile("outb %%al, %%dx" ::"d"(port), "a"(value));
}
void io_out16(PORT_ADDR port, uint16_t value) {
    __asm__ volatile("out %%ax, %%dx" ::"d"(port), "a"(value));
}
void io_out32(PORT_ADDR port, uint32_t value) {
    __asm__ volatile("out %%eax, %%dx" ::"d"(port), "a"(value));
}
uint8_t io_in8(PORT_ADDR port) {
    uint8_t result = 0;
    __asm__ volatile("in %%dx, %%al" : "=a"(result) : "d"(port));
    return result;
}
uint16_t io_in16(PORT_ADDR port) {
    uint16_t result = 0;
    __asm__ volatile("in %%dx, %%ax" : "=a"(result) : "d"(port));
    return result;
}
uint32_t io_in32(PORT_ADDR port) {
    uint32_t result = 0;
    __asm__ volatile("in %%dx, %%eax" : "=a"(result) : "d"(port));
    return result;
}
void io_in16_rep(PORT_ADDR port, void *buf, size_t len) {
    __asm__ volatile("rep insw" ::"d"(port), "D"(buf), "c"(len));
}
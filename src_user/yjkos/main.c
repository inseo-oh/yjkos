// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include "command/command.h"
#include "disk.h"
#include "disk_ata.h"
#include "fs.h"
#include "ps2.h"
#include <kernel/result.h>
#include <toolbox/heap.h>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.h>
#include <toolbox/base.h>
#include <toolbox/heap.h>
#include <toolbox/ctors.h>
#include <string.h>
#include <user/syscall.h>
#include <user/system.h>
#include <user/term.h>
#include <vector.h>

void _start(void) {
    run_constructors();
    term_init();
    printf("Starting YJK/OS...\n");
    term_flush();
    ps2_init();
    disk_ata_init();
    disk_discover_partitions();
    term_flush();

    RESULT res;
    FS_OPENED_FILE *file;
    res = fs_open_file(&file, "A:\\harddisk\\yjkos");
    if (res != RESULT_OK) {
        printf("Failed to open A:\\harddisk\\yjkos\n");
        while (1) {
        }
    }
    fs_opened_file_seek(file, 0, FS_SEEK_END);
    long file_size = fs_opened_file_tell(file);
    fs_opened_file_seek(file, 0, FS_SEEK_BEG);
    uint8_t *file_contents = heap_malloc((size_t)file_size);
    if (file_contents == NULL) {
        printf("Failed to allocate memory\n");
        while (1) {
        }
    }
    res = fs_opened_file_read(file, file_contents, &file_size);
    if (res != RESULT_OK) {
        printf("Failed to read A:\\harddisk\\yjkos\n");
        while (1) {
        }
    }
    fs_opened_file_destroy(file);
    printf("Read executable (%ldKiB)\n", file_size / 1024);
    res = syscall_load_program(file_contents, file_size);
    heap_free(file_contents);
    if (res != RESULT_OK) {
        printf("Failed to load program A:\\harddisk\\yjkos\n");
        while (1) {
        }
    }
    printf("OK\n");

    command_run();
    while (1) {
    }
}

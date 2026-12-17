// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include "command/command.hh"
#include "disk.hh"
#include "disk_ata.hh"
#include "fs.hh"
#include "ps2.hh"
#include <kernel/result.hh>
#include <new.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.hh>
#include <toolbox/base.hh>
#include <toolbox/ctors.hh>
#include <toolbox/string.hh>
#include <user/syscall.hh>
#include <user/system.hh>
#include <user/term.hh>
#include <vector.hh>

extern "C" void _start(void) {
    tb::run_constructors();
    u::term::init();
    tb_printf("Starting YJK/OS...\n");
    u::term::flush();
    u::ps2::init();
    u::disk_ata::init();
    u::disk::discover_partitions();
    u::term::flush();

    krnl::RESULT res;
    u::fs::OPENED_FILE *file;
    res = u::fs::open_file(&file, "A:\\harddisk\\yjkos");
    if (res != krnl::RESULT_OK) {
        tb_printf("Failed to open A:\\harddisk\\yjkos\n");
        while (1) {
        }
    }
    file->seek(0, u::fs::SEEK_END);
    long file_size = file->tell();
    file->seek(0, u::fs::SEEK_BEG);
    uint8_t *file_contents = new (NOTHROW) uint8_t[file_size];
    if (file_contents == NULL) {
        tb_printf("Failed to allocate memory\n");
        while (1) {
        }
    }
    res = file->read(file_contents, &file_size);
    if (res != krnl::RESULT_OK) {
        tb_printf("Failed to read A:\\harddisk\\yjkos\n");
        while (1) {
        }
    }
    delete file;
    tb_printf("Read executable (%ldKiB)\n", file_size / 1024);
    res = u::syscall::load_program(file_contents, file_size);
    delete[] file_contents;
    if (res != krnl::RESULT_OK) {
        tb_printf("Failed to load program A:\\harddisk\\yjkos\n");
        while (1) {
        }
    }
    tb_printf("OK\n");

    u::command::run();
    while (1) {
    }
}

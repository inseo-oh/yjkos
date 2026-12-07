/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include <kernel/result.hh>
#include <kernel/phys.hh>
#include <kernel/mem/vmm.hh>
#include <new.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.hh>
#include <toolbox/base.hh>
#include <toolbox/string.hh>
#include <user/syscall.hh>
#include <user/term.hh>

static const int screen_width = 80;
static const int screen_height = 25;
static const int screen_memory_size = (screen_width * screen_height * 2);

static krnl::RESULT push_char(char **str, char c) {
    char *old_str = *str;
    long old_strlen = tb::string::strlen(old_str);
    char *new_str = new (NOTHROW) char[old_strlen + 2];
    if (new_str == NULL) {
        return krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
    }
    for (long i = 0; i <= old_strlen; i++) {
        new_str[i] = old_str[i];
    }
    delete[] old_str;
    new_str[old_strlen] = c;
    new_str[old_strlen + 1] = 0;
    *str = new_str;
    return krnl::RESULT_OK;
}

typedef enum {
    BLACK,
    BLUE,
    GREEN,
    CYAN,
    RED,
    MAGENTA,
    BROWN,
    LIGHT_GRAY,
    DARK_GRAY,
    LIGHT_BLUE,
    LIGHT_GREEN,
    LIGHT_CYAN,
    LIGHT_RED,
    LIGHT_MAGENTA,
    YELLOW,
    WHITE
} COLOR;

static uint8_t volatile *s_screen_memory;
static long s_cursor;
static long s_flush_start_cursor;
static char *s_text_buf;
static bool s_was_auto_newline;
static COLOR s_text_color;
static COLOR s_background_color;

static krnl::RESULT push_text_buf_char(char c) {
    krnl::RESULT res = push_char(&s_text_buf, c);
    return res;
}
static void reset_text_buf(void) {
    delete[] s_text_buf;
    s_text_buf = new (NOTHROW) char[1];
    tb_assert(s_text_buf != NULL);
    s_text_buf[0] = '\0';
}

static uint8_t attr_byte(void) {
    return (s_background_color << 4) | s_text_color;
}
static uint8_t get_char_byte(long offset) {
    tb_assert(offset < screen_memory_size);
    return s_screen_memory[offset];
}
static void set_char_byte(long offset, uint8_t value) {
    tb_assert(offset < screen_memory_size);
    s_screen_memory[offset] = value;
}
static void do_flush(void) {
    long flush_len = tb::string::strlen(s_text_buf);
    long flush_end_cursor = s_flush_start_cursor + flush_len;
    tb_assert(flush_end_cursor == s_cursor);
    tb_assert(flush_end_cursor <= screen_width * screen_height);
    uint8_t attr = attr_byte();
    for (long i = 0; i < flush_len; i++) {
        char c = s_text_buf[i];
        long offset = (s_flush_start_cursor + i) * 2;
        set_char_byte(offset, (0x20 <= c && c <= 0x7e) ? c : '?');
        set_char_byte(offset + 1, attr);
    }
    s_flush_start_cursor = s_cursor;
    reset_text_buf();
}
static long get_cursor_y_pos(void) {
    return s_cursor / screen_width;
}
static long get_cursor_x_pos(void) {
    return s_cursor % screen_width;
}
static void set_cursor_pos(long x, long y) {
    tb_assert(x < screen_width);
    tb_assert(y < screen_height);
    s_cursor = y * screen_width + x;
    s_flush_start_cursor = s_cursor;
    s_was_auto_newline = false;
}
static void clear(void) {
    uint8_t attr = attr_byte();
    for (long n = 0; n < screen_memory_size; n += 2) {
        set_char_byte(n, ' ');
        set_char_byte(n + 1, attr);
    }
}
static void clear_line(void) {
    long y_pos = get_cursor_y_pos();
    uint8_t attr = attr_byte();
    long base = y_pos * screen_width * 2;
    for (long n = 0; n < (screen_width * 2); n += 2) {
        set_char_byte(base + n, ' ');
        set_char_byte(base + n + 1, attr);
    }
}
static void scroll(void) {
    long src_offset = screen_width * 2;
    long dest_offset = 0;
    for (int y = 0; y < screen_height - 1; y++) {
        for (int x = 0; x < screen_width * 2; x++) {
            int src = get_char_byte(src_offset);
            set_char_byte(dest_offset, src);
            src_offset += 1;
            dest_offset += 1;
        }
    }
    /* Clear last line */
    set_cursor_pos(0, screen_height - 1);
    clear_line();
}
static void write_char(char c) {
    bool auto_newline = false;
    switch (c) {
    case '\n': {
        do_flush();
        if (s_was_auto_newline) {
            s_was_auto_newline = false;
            return;
        }
        long old_y = get_cursor_y_pos();
        if (old_y >= screen_height - 1) {
            scroll();
        } else {
            set_cursor_pos(0, old_y + 1);
        }
        break;
    }
    case '\r': {
        do_flush();
        long old_y = get_cursor_y_pos();
        if (screen_height - 1 < old_y) {
            set_cursor_pos(0, screen_height - 1);
        } else {
            set_cursor_pos(0, old_y);
        }
        break;
    }
    case '\x08': {
        do_flush();
        if (s_cursor > 0) {
            s_cursor -= 1;
            s_flush_start_cursor = s_cursor;
        }
        break;
    }
    default: {
        if (s_cursor >= screen_width * screen_height) {
            do_flush();
            scroll();
        }
        if (push_text_buf_char(c) == krnl::RESULT_OK) {
            s_cursor += 1;
            auto_newline = s_cursor % screen_width == 0;
        }
        break;
    }
    }
    s_was_auto_newline = auto_newline;
}
void u::term::flush(void) {
    if (s_screen_memory == NULL) {
        return;
    }
    do_flush();
}
void u::term::init(void) {
    if (s_screen_memory != NULL) {
        return;
    }
    reset_text_buf();
    void *screen_memory;
    krnl::RESULT res = u::syscall::vmm_map(&screen_memory, krnl::PHYS_PTR(0xb8000), screen_memory_size, krnl::VMM_MAP_FLAG_WRITE);
    tb_assert(res == krnl::RESULT_OK);
    s_screen_memory = static_cast<uint8_t *>(screen_memory);
    s_text_color = LIGHT_GRAY;
    s_background_color = BLACK;
    clear();
}
void u::term::write(char const *str) {
    if (s_screen_memory == NULL) {
        return;
    }
    for (char const *next_chr = str; *next_chr != 0; next_chr++) {
        write_char(*next_chr);
    }
}

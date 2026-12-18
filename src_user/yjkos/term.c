// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include <kernel/mem/vmm.h>
#include <kernel/phys.h>
#include <kernel/result.h>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.h>
#include <toolbox/base.h>
#include <user/syscall.h>
#include <user/term.h>

enum {
    SCREEN_WIDTH = 80,
    SCREEN_HEIGHT = 25,
    SCREEN_MEM_SIZE = (SCREEN_WIDTH * SCREEN_HEIGHT * 2)
};

typedef enum COLOR {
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

static uint8_t volatile *s_screen_mem;
static long s_cursor;
static long s_flush_start_cursor;
static char s_pending_text_buf[SCREEN_WIDTH * SCREEN_HEIGHT];
static long s_pending_text_buf_len;
static uint32_t s_packed_console_chars;
static uint32_t s_packed_console_char_count;
static bool s_was_auto_newline;
static COLOR s_text_color;
static COLOR s_bg_color;

static RESULT append_pending_text_char(char c) {
    assert(s_pending_text_buf_len < SCREEN_WIDTH * SCREEN_HEIGHT);
    s_pending_text_buf[s_pending_text_buf_len++] = c;
    return RESULT_OK;
}
static void reset_pending_text_buf(void) {
    s_pending_text_buf_len = 0;
}
static void flush_console_output(void) {
    if (s_packed_console_char_count == 0) {
        return;
    }
    syscall_console_write_chars(s_packed_console_chars, s_packed_console_char_count);
    s_packed_console_chars = 0;
    s_packed_console_char_count = 0;
}

static uint8_t text_attr_byte(void) {
    return (s_bg_color << 4) | s_text_color;
}
static uint8_t get_screen_mem_byte(long byte_offset) {
    assert(byte_offset < SCREEN_MEM_SIZE);
    return s_screen_mem[byte_offset];
}
static void set_screen_mem_byte(long byte_offset, uint8_t byte_value) {
    assert(byte_offset < SCREEN_MEM_SIZE);
    s_screen_mem[byte_offset] = byte_value;
}
static void flush_pending_text_to_screen(void) {
    long pending_text_len = s_pending_text_buf_len;
    long flush_end_cursor = s_flush_start_cursor + pending_text_len;
    assert(flush_end_cursor == s_cursor);
    assert(flush_end_cursor <= SCREEN_WIDTH * SCREEN_HEIGHT);
    uint8_t text_attr = text_attr_byte();
    for (long i = 0; i < pending_text_len; i++) {
        char c = s_pending_text_buf[i];
        long offset = (s_flush_start_cursor + i) * 2;
        set_screen_mem_byte(offset, (0x20 <= c && c <= 0x7e) ? c : '?');
        set_screen_mem_byte(offset + 1, text_attr);
    }
    s_flush_start_cursor = s_cursor;
    reset_pending_text_buf();
}
static long get_cursor_y_pos(void) {
    return s_cursor / SCREEN_WIDTH;
}
static long get_cursor_x_pos(void) {
    return s_cursor % SCREEN_WIDTH;
}
static void set_cursor_pos(long x, long y) {
    assert(x < SCREEN_WIDTH);
    assert(y < SCREEN_HEIGHT);
    s_cursor = y * SCREEN_WIDTH + x;
    s_flush_start_cursor = s_cursor;
    s_was_auto_newline = false;
}
static void clear_screen(void) {
    uint8_t text_attr = text_attr_byte();
    for (long n = 0; n < SCREEN_MEM_SIZE; n += 2) {
        set_screen_mem_byte(n, ' ');
        set_screen_mem_byte(n + 1, text_attr);
    }
}
static void clear_line(void) {
    long y_pos = get_cursor_y_pos();
    uint8_t text_attr = text_attr_byte();
    long line_start_byte_offset = y_pos * SCREEN_WIDTH * 2;
    for (long n = 0; n < (SCREEN_WIDTH * 2); n += 2) {
        set_screen_mem_byte(line_start_byte_offset + n, ' ');
        set_screen_mem_byte(line_start_byte_offset + n + 1, text_attr);
    }
}
static void scroll(void) {
    long src_offset = SCREEN_WIDTH * 2;
    long dest_offset = 0;
    for (int y = 0; y < SCREEN_HEIGHT - 1; y++) {
        for (int x = 0; x < SCREEN_WIDTH * 2; x++) {
            int screen_byte_value = get_screen_mem_byte(src_offset);
            set_screen_mem_byte(dest_offset, screen_byte_value);
            src_offset += 1;
            dest_offset += 1;
        }
    }
    // Clear last line
    set_cursor_pos(0, SCREEN_HEIGHT - 1);
    clear_line();
}
static void write_char(char c) {
    bool auto_newline = false;
    switch (c) {
    case '\n': {
        flush_pending_text_to_screen();
        if (s_was_auto_newline) {
            s_was_auto_newline = false;
            return;
        }
        long old_y = get_cursor_y_pos();
        if (old_y >= SCREEN_HEIGHT - 1) {
            scroll();
        } else {
            set_cursor_pos(0, old_y + 1);
        }
        break;
    }
    case '\r': {
        flush_pending_text_to_screen();
        long old_y = get_cursor_y_pos();
        if (SCREEN_HEIGHT - 1 < old_y) {
            set_cursor_pos(0, SCREEN_HEIGHT - 1);
        } else {
            set_cursor_pos(0, old_y);
        }
        break;
    }
    case '\x08': {
        flush_pending_text_to_screen();
        if (s_cursor > 0) {
            s_cursor -= 1;
            s_flush_start_cursor = s_cursor;
        }
        break;
    }
    default: {
        if (s_cursor >= SCREEN_WIDTH * SCREEN_HEIGHT) {
            flush_pending_text_to_screen();
            scroll();
        }
        if (append_pending_text_char(c) == RESULT_OK) {
            s_cursor += 1;
            auto_newline = s_cursor % SCREEN_WIDTH == 0;
        }
        break;
    }
    }
    s_was_auto_newline = auto_newline;
}
void term_flush(void) {
    flush_console_output();
    if (s_screen_mem == NULL) {
        return;
    }
    flush_pending_text_to_screen();
}
void term_init(void) {
    if (s_screen_mem != NULL) {
        return;
    }
    reset_pending_text_buf();
    void *screen_mem;
    RESULT res = syscall_vmm_map(&screen_mem, (PHYS_PTR){.phys_addr = 0xb8000}, SCREEN_MEM_SIZE, VMM_MAP_FLAG_WRITE);
    assert(res == RESULT_OK);
    s_screen_mem = (uint8_t *)(screen_mem);
    s_text_color = LIGHT_GRAY;
    s_bg_color = BLACK;
    clear_screen();
}
void term_write(char const *str) {
    if (s_screen_mem == NULL) {
        return;
    }
    for (char const *next_chr = str; *next_chr != 0; next_chr++) {
        write_char(*next_chr);
    }
}

// for printf
void _putchar(char ch) {
    s_packed_console_chars |= (uint32_t)(uint8_t)ch << (s_packed_console_char_count * 8);
    s_packed_console_char_count++;
    if (s_packed_console_char_count == 4 || ch == '\n') {
        flush_console_output();
    }

    char str[2] = {ch, 0};
    term_write(str);
}

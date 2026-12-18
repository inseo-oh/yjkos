// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once
#include <kernel/result.h>
#include <stdbool.h>
#include <stdint.h>

typedef struct PS2_PORT PS2_PORT;
typedef struct KBD_STATE KBD_STATE;

// Lock key flags
static const unsigned KBD_FLAG_LOCK_CAPS = 1u << 0;
static const unsigned KBD_FLAG_LOCK_NUM = 1u << 1;
static const unsigned KBD_FLAG_LOCK_SCROLL = 1u << 2;

// Modifier key flags
static const unsigned KBD_FLAG_MOD_LSHIFT = 1u << 8;
static const unsigned KBD_FLAG_MOD_RSHIFT = 1u << 9;
static const unsigned KBD_FLAG_MOD_LCTRL = 1u << 10;
static const unsigned KBD_FLAG_MOD_RCTRL = 1u << 11;
static const unsigned KBD_FLAG_MOD_LALT = 1u << 12;
static const unsigned KBD_FLAG_MOD_RALT = 1u << 13;
static const unsigned KBD_FLAG_MOD_LSUPER = 1u << 14;
static const unsigned KBD_FLAG_MOD_RSUPER = 1u << 15;

static const unsigned KBD_FLAG_MOD_SHIFT = KBD_FLAG_MOD_LSHIFT | KBD_FLAG_MOD_RSHIFT;
static const unsigned KBD_FLAG_MOD_CTRL = KBD_FLAG_MOD_LCTRL | KBD_FLAG_MOD_RCTRL;
static const unsigned KBD_FLAG_MOD_ALT = KBD_FLAG_MOD_LALT | KBD_FLAG_MOD_RALT;
static const unsigned KBD_FLAG_MOD_SUPER = KBD_FLAG_MOD_LSUPER | KBD_FLAG_MOD_RSUPER;

typedef enum KBD_KEY {
    KBD_KEY_INVALID = 0,

    KBD_KEY_ESCAPE,
    KBD_KEY_F1,
    KBD_KEY_F2,
    KBD_KEY_F3,
    KBD_KEY_F4,
    KBD_KEY_F5,
    KBD_KEY_F6,
    KBD_KEY_F7,
    KBD_KEY_F8,
    KBD_KEY_F9,
    KBD_KEY_F10,
    KBD_KEY_F11,
    KBD_KEY_F12,
    KBD_KEY_PRINT_SCREEN,
    KBD_KEY_SCROLL_LOCK,
    KBD_KEY_PAUSE,

    KBD_KEY_BACK_TICK,
    KBD_KEY_1,
    KBD_KEY_2,
    KBD_KEY_3,
    KBD_KEY_4,
    KBD_KEY_5,
    KBD_KEY_6,
    KBD_KEY_7,
    KBD_KEY_8,
    KBD_KEY_9,
    KBD_KEY_0,
    KBD_KEY_MINUS,
    KBD_KEY_EQUALS,
    KBD_KEY_BACKSPACE,

    KBD_KEY_TAB,
    KBD_KEY_Q,
    KBD_KEY_W,
    KBD_KEY_E,
    KBD_KEY_R,
    KBD_KEY_T,
    KBD_KEY_Y,
    KBD_KEY_U,
    KBD_KEY_I,
    KBD_KEY_O,
    KBD_KEY_P,
    KBD_KEY_OPEN_BRACKET,
    KBD_KEY_CLOSE_BRACKET,
    KBD_KEY_BASKSLASH,

    KBD_KEY_CAPS_LOCK,
    KBD_KEY_A,
    KBD_KEY_S,
    KBD_KEY_D,
    KBD_KEY_F,
    KBD_KEY_G,
    KBD_KEY_H,
    KBD_KEY_J,
    KBD_KEY_K,
    KBD_KEY_L,
    KBD_KEY_SEMICOLON,
    KBD_KEY_QUOTE,
    KBD_KEY_ENTER,

    KBD_KEY_LSHIFT,
    KBD_KEY_Z,
    KBD_KEY_X,
    KBD_KEY_C,
    KBD_KEY_V,
    KBD_KEY_B,
    KBD_KEY_N,
    KBD_KEY_M,
    KBD_KEY_COMMA,
    KBD_KEY_DOT,
    KBD_KEY_SLASH,
    KBD_KEY_RSHIFT,

    KBD_KEY_LCTRL,
    KBD_KEY_LSUPER,
    KBD_KEY_LALT,
    KBD_KEY_SPACE,
    KBD_KEY_RALT,
    KBD_KEY_RSUPER,
    KBD_KEY_MENU,
    KBD_KEY_RCTRL,

    KBD_KEY_INSERT,
    KBD_KEY_DELETE,
    KBD_KEY_HOME,
    KBD_KEY_END,
    KBD_KEY_PAGE_UP,
    KBD_KEY_PAGE_DOWN,
    KBD_KEY_UP,
    KBD_KEY_DOWN,
    KBD_KEY_LEFT,
    KBD_KEY_RIGHT,

    KBD_KEY_NUM_LOCK,
    KBD_KEY_NUMPAD_DIV,
    KBD_KEY_NUMPAD_MUL,
    KBD_KEY_NUMPAD_SUB,
    KBD_KEY_NUMPAD_7,
    KBD_KEY_NUMPAD_8,
    KBD_KEY_NUMPAD_9,
    KBD_KEY_NUMPAD_4,
    KBD_KEY_NUMPAD_5,
    KBD_KEY_NUMPAD_6,
    KBD_KEY_NUMPAD_ADD,
    KBD_KEY_NUMPAD_1,
    KBD_KEY_NUMPAD_2,
    KBD_KEY_NUMPAD_3,
    KBD_KEY_NUMPAD_0,
    KBD_KEY_NUMPAD_POINT,
    KBD_KEY_NUMPAD_ENTER,

    KBD_KEY_COUNT
} KBD_KEY;

typedef struct KBD_KEY_EVENT {
    KBD_KEY key;
    char ch;
    bool is_down : 1;
} KBD_KEY_EVENT;

RESULT kbd_register_kbd(PS2_PORT *port);
RESULT kbd_ps2_byte_received(PS2_PORT *port, uint8_t byte);
bool kbd_pull_event(KBD_KEY_EVENT *event_out);

/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

#ifndef USER_YJKOS_H__
#define USER_YJKOS_H__
#include <kernel/result.hh>
#include <stdint.h>

namespace u {

namespace ps2 {
struct PORT;
} // namespace ps2

namespace kbd {

/* Lock key flags */
static const unsigned FLAG_LOCK_CAPS = 1u << 0;
static const unsigned FLAG_LOCK_NUM = 1u << 1;
static const unsigned FLAG_LOCK_SCROLL = 1u << 2;

/* Modifier key flags */
static const unsigned FLAG_MOD_LSHIFT = 1u << 8;
static const unsigned FLAG_MOD_RSHIFT = 1u << 9;
static const unsigned FLAG_MOD_LCTRL = 1u << 10;
static const unsigned FLAG_MOD_RCTRL = 1u << 11;
static const unsigned FLAG_MOD_LALT = 1u << 12;
static const unsigned FLAG_MOD_RALT = 1u << 13;
static const unsigned FLAG_MOD_LSUPER = 1u << 14;
static const unsigned FLAG_MOD_RSUPER = 1u << 15;

static const unsigned FLAG_MOD_SHIFT = FLAG_MOD_LSHIFT | FLAG_MOD_RSHIFT;
static const unsigned FLAG_MOD_CTRL = FLAG_MOD_LCTRL | FLAG_MOD_RCTRL;
static const unsigned FLAG_MOD_ALT = FLAG_MOD_LALT | FLAG_MOD_RALT;
static const unsigned FLAG_MOD_SUPER = FLAG_MOD_LSUPER | FLAG_MOD_RSUPER;

enum KEY {
    KEY_INVALID = 0,

    KEY_ESCAPE,
    KEY_F1,
    KEY_F2,
    KEY_F3,
    KEY_F4,
    KEY_F5,
    KEY_F6,
    KEY_F7,
    KEY_F8,
    KEY_F9,
    KEY_F10,
    KEY_F11,
    KEY_F12,
    KEY_PRINT_SCREEN,
    KEY_SCROLL_LOCK,
    KEY_PAUSE,

    KEY_BACK_TICK,
    KEY_1,
    KEY_2,
    KEY_3,
    KEY_4,
    KEY_5,
    KEY_6,
    KEY_7,
    KEY_8,
    KEY_9,
    KEY_0,
    KEY_MINUS,
    KEY_EQUALS,
    KEY_BACKSPACE,

    KEY_TAB,
    KEY_Q,
    KEY_W,
    KEY_E,
    KEY_R,
    KEY_T,
    KEY_Y,
    KEY_U,
    KEY_I,
    KEY_O,
    KEY_P,
    KEY_OPEN_BRACKET,
    KEY_CLOSE_BRACKET,
    KEY_BASKSLASH,

    KEY_CAPS_LOCK,
    KEY_A,
    KEY_S,
    KEY_D,
    KEY_F,
    KEY_G,
    KEY_H,
    KEY_J,
    KEY_K,
    KEY_L,
    KEY_SEMICOLON,
    KEY_QUOTE,
    KEY_ENTER,

    KEY_LSHIFT,
    KEY_Z,
    KEY_X,
    KEY_C,
    KEY_V,
    KEY_B,
    KEY_N,
    KEY_M,
    KEY_COMMA,
    KEY_DOT,
    KEY_SLASH,
    KEY_RSHIFT,

    KEY_LCTRL,
    KEY_LSUPER,
    KEY_LALT,
    KEY_SPACE,
    KEY_RALT,
    KEY_RSUPER,
    KEY_MENU,
    KEY_RCTRL,

    KEY_INSERT,
    KEY_DELETE,
    KEY_HOME,
    KEY_END,
    KEY_PAGE_UP,
    KEY_PAGE_DOWN,
    KEY_UP,
    KEY_DOWN,
    KEY_LEFT,
    KEY_RIGHT,

    KEY_NUM_LOCK,
    KEY_NUMPAD_DIV,
    KEY_NUMPAD_MUL,
    KEY_NUMPAD_SUB,
    KEY_NUMPAD_7,
    KEY_NUMPAD_8,
    KEY_NUMPAD_9,
    KEY_NUMPAD_4,
    KEY_NUMPAD_5,
    KEY_NUMPAD_6,
    KEY_NUMPAD_ADD,
    KEY_NUMPAD_1,
    KEY_NUMPAD_2,
    KEY_NUMPAD_3,
    KEY_NUMPAD_0,
    KEY_NUMPAD_POINT,
    KEY_NUMPAD_ENTER,

    KEY_COUNT
};

/** Describes a key press or release event. */
struct KEY_EVENT {
    KEY key;          /**< Key associated with the event. */
    char chr;         /**< Character produced by the key, when applicable. */
    bool is_down : 1; /**< True when pressed; false when released. */
};

krnl::RESULT add(ps2::PORT *port);
krnl::RESULT ps2_byte_received(ps2::PORT *port, uint8_t byte);
/** Retrieves the next queued key event, if one is available. */
bool pull_event(KEY_EVENT *out);

} /* namespace kbd */

} /* namespace u */

#endif

/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#include "kbd.hh"
#include "new.hh"
#include "ps2.hh"
#include <kernel/result.hh>
#include <queue.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.hh>
#include <toolbox/base.hh>
#include <vector.hh>

enum KBD_INPUT_STATE {
    KBD_INPUT_STATE_DEFAULT,
    KBD_INPUT_STATE_WAITING_RESP_DATA,
    KBD_INPUT_STATE_WAITING_E0EXT,
    KBD_INPUT_STATE_WAITING_E1EXT1,
    KBD_INPUT_STATE_WAITING_E1EXT2,
    KBD_INPUT_STATE_WAITING_NORMAL_RELEASE,
    KBD_INPUT_STATE_WAITING_E0_RELEASE,
    KBD_INPUT_STATE_WAITING_E1_RELEASE1,
    KBD_INPUT_STATE_WAITING_E1_RELEASE2
};

#define MAX_RESEND_COUNT 3

#define CMD_SETLEDS 0xed
#define CMD_ECHO 0xee
#define CMD_SCANCODESET 0xf0

#define RESP_ECHO 0xee

enum KBD_CMD_STATE {
    KBD_CMD_STATE_QUEUED,
    KBD_CMD_STATE_WAITING_RESP,
    KBD_CMD_STATE_SUCCESS,
    KBD_CMD_STATE_FAILED
};

struct KBD_CMD {
    KBD_CMD_STATE state;
    uint8_t resp_data;
    uint8_t cmd_byte, resend_count, expects_resp_data;
    bool no_retry : 1, async : 1;
};

/* Print Screen key related flags */
#define FLAG_FAKELSHIFT_DOWN (1U << 0)
#define FLAG_FAKENUMPADMUL_DOWN (1U << 1)
/* Pause key related flags */
#define FLAG_FAKELCTRL_DOWN (1U << 2)
#define FLAG_FAKENUMLOCK_DOWN (1U << 3)

struct u::kbd::KBD_STATE {
    KBD_INPUT_STATE input_state;
    u::ps2::PORT *port;
    uint8_t special_key_seq_flags, scancode_bytes[8], next_scancode_byte_idx;
    tb::VECTOR<KBD_CMD *> cmd_queue;
};

static void cmd_finished(u::kbd::KBD_STATE *kbd_state, KBD_CMD_STATE final_state) {
    tb_assert(kbd_state);
    while (kbd_state->cmd_queue.len() != 0) {
        KBD_CMD *cmd = kbd_state->cmd_queue[kbd_state->cmd_queue.len() - 1];
        kbd_state->cmd_queue.pop();
        cmd->state = final_state;
        if (cmd->async) {
            delete cmd;
        }
        if (kbd_state->cmd_queue.len() == 0) {
            return;
        }

        /* Start the next queued command. */
        cmd = kbd_state->cmd_queue[kbd_state->cmd_queue.len() - 1];
        cmd->state = KBD_CMD_STATE_WAITING_RESP;
        krnl::RESULT res = kbd_state->port->send_byte(cmd->cmd_byte);
        if (res == krnl::RESULT_OK) {
            return;
        }
        tb_printf("failed to send command %#x from queue\n", cmd->cmd_byte);
        final_state = KBD_CMD_STATE_FAILED;
    }
}

struct SCANCODE_MAPPING {
    uint8_t scancode;
    u::kbd::KEY key;
};

static u::kbd::KEY lookup_scancode(SCANCODE_MAPPING const *map, size_t map_len, uint8_t scancode) {
    for (size_t i = 0; i < map_len; i++) {
        if (map[i].scancode == scancode) {
            return map[i].key;
        }
    }
    return u::kbd::KEY_INVALID;
}

static SCANCODE_MAPPING const KEYMAP_DEFAULT[] = {
    {0x76, u::kbd::KEY_ESCAPE},
    {0x05, u::kbd::KEY_F1},
    {0x06, u::kbd::KEY_F2},
    {0x04, u::kbd::KEY_F3},
    {0x0c, u::kbd::KEY_F4},
    {0x03, u::kbd::KEY_F5},
    {0x0b, u::kbd::KEY_F6},
    {0x83, u::kbd::KEY_F7},
    {0x0a, u::kbd::KEY_F8},
    {0x01, u::kbd::KEY_F9},
    {0x09, u::kbd::KEY_F10},
    {0x78, u::kbd::KEY_F11},
    {0x07, u::kbd::KEY_F12},
    {0x7e, u::kbd::KEY_SCROLL_LOCK},
    {0x0e, u::kbd::KEY_BACK_TICK},
    {0x16, u::kbd::KEY_1},
    {0x1e, u::kbd::KEY_2},
    {0x26, u::kbd::KEY_3},
    {0x25, u::kbd::KEY_4},
    {0x2e, u::kbd::KEY_5},
    {0x36, u::kbd::KEY_6},
    {0x3d, u::kbd::KEY_7},
    {0x3e, u::kbd::KEY_8},
    {0x46, u::kbd::KEY_9},
    {0x45, u::kbd::KEY_0},
    {0x4e, u::kbd::KEY_MINUS},
    {0x55, u::kbd::KEY_EQUALS},
    {0x66, u::kbd::KEY_BACKSPACE},
    {0x0d, u::kbd::KEY_TAB},
    {0x15, u::kbd::KEY_Q},
    {0x1d, u::kbd::KEY_W},
    {0x24, u::kbd::KEY_E},
    {0x2d, u::kbd::KEY_R},
    {0x2c, u::kbd::KEY_T},
    {0x35, u::kbd::KEY_Y},
    {0x3c, u::kbd::KEY_U},
    {0x43, u::kbd::KEY_I},
    {0x44, u::kbd::KEY_O},
    {0x4d, u::kbd::KEY_P},
    {0x54, u::kbd::KEY_OPEN_BRACKET},
    {0x5b, u::kbd::KEY_CLOSE_BRACKET},
    {0x5d, u::kbd::KEY_BASKSLASH},
    {0x58, u::kbd::KEY_CAPS_LOCK},
    {0x1c, u::kbd::KEY_A},
    {0x1b, u::kbd::KEY_S},
    {0x23, u::kbd::KEY_D},
    {0x2b, u::kbd::KEY_F},
    {0x34, u::kbd::KEY_G},
    {0x33, u::kbd::KEY_H},
    {0x3b, u::kbd::KEY_J},
    {0x42, u::kbd::KEY_K},
    {0x4b, u::kbd::KEY_L},
    {0x4c, u::kbd::KEY_SEMICOLON},
    {0x52, u::kbd::KEY_QUOTE},
    {0x5a, u::kbd::KEY_ENTER},
    {0x12, u::kbd::KEY_LSHIFT},
    {0x1a, u::kbd::KEY_Z},
    {0x22, u::kbd::KEY_X},
    {0x21, u::kbd::KEY_C},
    {0x2a, u::kbd::KEY_V},
    {0x32, u::kbd::KEY_B},
    {0x31, u::kbd::KEY_N},
    {0x3a, u::kbd::KEY_M},
    {0x41, u::kbd::KEY_COMMA},
    {0x49, u::kbd::KEY_DOT},
    {0x4a, u::kbd::KEY_SLASH},
    {0x59, u::kbd::KEY_RSHIFT},
    {0x14, u::kbd::KEY_LCTRL},
    {0x11, u::kbd::KEY_LALT},
    {0x29, u::kbd::KEY_SPACE},
    {0x77, u::kbd::KEY_NUM_LOCK},
    {0x7c, u::kbd::KEY_NUMPAD_MUL},
    {0x7b, u::kbd::KEY_NUMPAD_SUB},
    {0x6c, u::kbd::KEY_NUMPAD_7},
    {0x75, u::kbd::KEY_NUMPAD_8},
    {0x7d, u::kbd::KEY_NUMPAD_9},
    {0x6b, u::kbd::KEY_NUMPAD_4},
    {0x73, u::kbd::KEY_NUMPAD_5},
    {0x74, u::kbd::KEY_NUMPAD_6},
    {0x79, u::kbd::KEY_NUMPAD_ADD},
    {0x69, u::kbd::KEY_NUMPAD_1},
    {0x72, u::kbd::KEY_NUMPAD_2},
    {0x7a, u::kbd::KEY_NUMPAD_3},
    {0x70, u::kbd::KEY_NUMPAD_0},
    {0x71, u::kbd::KEY_NUMPAD_POINT},
};

static SCANCODE_MAPPING const KEYMAP_E0[] = {
    {0x1f, u::kbd::KEY_LSUPER},
    {0x11, u::kbd::KEY_RALT},
    {0x27, u::kbd::KEY_RSUPER},
    {0x2f, u::kbd::KEY_MENU},
    {0x14, u::kbd::KEY_RCTRL},
    {0x70, u::kbd::KEY_INSERT},
    {0x71, u::kbd::KEY_DELETE},
    {0x6c, u::kbd::KEY_HOME},
    {0x69, u::kbd::KEY_END},
    {0x7d, u::kbd::KEY_PAGE_UP},
    {0x7a, u::kbd::KEY_PAGE_DOWN},
    {0x75, u::kbd::KEY_UP},
    {0x72, u::kbd::KEY_DOWN},
    {0x6b, u::kbd::KEY_LEFT},
    {0x74, u::kbd::KEY_RIGHT},
    {0x4a, u::kbd::KEY_NUMPAD_DIV},
    {0x5a, u::kbd::KEY_NUMPAD_ENTER},
};

/* TODO: Multimedia keys */

#undef KEY_NORMAL
#undef KEY_WITH_SHIFTED
#undef KEY_WITH_NUMLOCK

static void report_bad_scancode(u::kbd::KBD_STATE *kbd_state) {
    static char const *MSG_HEADER = "bad scancode sequence";
    tb_assert(kbd_state);
    /* TODO: Find better ways to print than below mess */
    switch (kbd_state->next_scancode_byte_idx) {
    case 1:
        tb_printf("%s %#x\n", MSG_HEADER, kbd_state->scancode_bytes[0]);
        break;
    case 2:
        tb_printf("%s %#x %#x\n", MSG_HEADER, kbd_state->scancode_bytes[0], kbd_state->scancode_bytes[1]);
        break;
    case 3:
        tb_printf("%s %#x %#x %#x\n", MSG_HEADER, kbd_state->scancode_bytes[0], kbd_state->scancode_bytes[1], kbd_state->scancode_bytes[2]);
        break;
    case 4:
        tb_printf("%s %#x %#x %#x %#x\n", MSG_HEADER, kbd_state->scancode_bytes[0], kbd_state->scancode_bytes[1], kbd_state->scancode_bytes[2], kbd_state->scancode_bytes[3]);
        break;
    case 5:
        tb_printf("%s %#x %#x %#x %#x %#x\n", MSG_HEADER, kbd_state->scancode_bytes[0], kbd_state->scancode_bytes[1], kbd_state->scancode_bytes[2], kbd_state->scancode_bytes[3], kbd_state->scancode_bytes[4]);
        break;
    case 6:
        tb_printf("%s %#x %#x %#x %#x %#x %#x\n", MSG_HEADER, kbd_state->scancode_bytes[0], kbd_state->scancode_bytes[1], kbd_state->scancode_bytes[2], kbd_state->scancode_bytes[3], kbd_state->scancode_bytes[4], kbd_state->scancode_bytes[5]);
        break;
    case 7:
        tb_printf("%s %#x %#x %#x %#x %#x %#x %#x\n", MSG_HEADER, kbd_state->scancode_bytes[0], kbd_state->scancode_bytes[1], kbd_state->scancode_bytes[2], kbd_state->scancode_bytes[3], kbd_state->scancode_bytes[4], kbd_state->scancode_bytes[5], kbd_state->scancode_bytes[6]);
        break;
    case 8:
        tb_printf("%s %#x %#x %#x %#x %#x %#x %#x %#x\n", MSG_HEADER, kbd_state->scancode_bytes[0], kbd_state->scancode_bytes[1], kbd_state->scancode_bytes[2], kbd_state->scancode_bytes[3], kbd_state->scancode_bytes[4], kbd_state->scancode_bytes[5], kbd_state->scancode_bytes[6], kbd_state->scancode_bytes[7]);
        break;
    default:
        tb_assert(false);
    }
}

static void kbd_key_pressed(u::kbd::KEY key);
static void kbd_key_released(u::kbd::KEY key);

static void key_pressed(u::kbd::KBD_STATE *kbd_state, u::kbd::KEY key) {
    if (key == u::kbd::KEY_INVALID) {
        report_bad_scancode(kbd_state);
        return;
    }
    kbd_key_pressed(key);
}

static void key_released(u::kbd::KBD_STATE *kbd_state, u::kbd::KEY key) {
    if (key == u::kbd::KEY_INVALID) {
        report_bad_scancode(kbd_state);
        return;
    }
    kbd_key_released(key);
}

static void check_printscreen_press(u::kbd::KBD_STATE *kbd_state) {
    tb_assert(kbd_state);
    uint8_t flagmask = FLAG_FAKELSHIFT_DOWN | FLAG_FAKENUMPADMUL_DOWN;

    if ((kbd_state->special_key_seq_flags & flagmask) == flagmask) {
        key_pressed(kbd_state, u::kbd::KEY_PRINT_SCREEN);
    }
}

static void check_printscreen_release(u::kbd::KBD_STATE *kbd_state) {
    tb_assert(kbd_state);
    uint8_t flagmask = FLAG_FAKELSHIFT_DOWN | FLAG_FAKENUMPADMUL_DOWN;

    if ((kbd_state->special_key_seq_flags & flagmask) == 0) {
        key_released(kbd_state, u::kbd::KEY_PRINT_SCREEN);
    }
}

static void check_pause_press(u::kbd::KBD_STATE *kbd_state) {
    tb_assert(kbd_state);
    uint8_t flagmask = FLAG_FAKELCTRL_DOWN | FLAG_FAKENUMLOCK_DOWN;

    if ((kbd_state->special_key_seq_flags & flagmask) == flagmask) {
        key_pressed(kbd_state, u::kbd::KEY_PAUSE);
    }
}

static void check_pause_release(u::kbd::KBD_STATE *kbd_state) {
    tb_assert(kbd_state);
    uint8_t flagmask = FLAG_FAKELCTRL_DOWN | FLAG_FAKENUMLOCK_DOWN;

    if ((kbd_state->special_key_seq_flags & flagmask) == 0) {
        key_released(kbd_state, u::kbd::KEY_PAUSE);
    }
}

static void ack_received(u::kbd::KBD_STATE *kbd_state) {
    KBD_CMD *cmd = kbd_state->cmd_queue[kbd_state->cmd_queue.len() - 1];
    if (cmd == NULL) {
        tb_printf("received ACK, but there are no commands\n");
        return;
    }
    if (cmd->state != KBD_CMD_STATE_WAITING_RESP) {
        tb_printf("received ACK on command %#x with incorrect state(expected %d, got %d)\n", cmd->cmd_byte, KBD_CMD_STATE_WAITING_RESP, cmd->state);
    } else {
        if (cmd->expects_resp_data) {
            kbd_state->input_state = KBD_INPUT_STATE_WAITING_RESP_DATA;
        } else {
            cmd_finished(kbd_state, KBD_CMD_STATE_SUCCESS);
        }
    }
}

static void resend_received(u::kbd::KBD_STATE *kbd_state) {
    KBD_CMD *cmd = kbd_state->cmd_queue[kbd_state->cmd_queue.len() - 1];
    if (cmd == NULL) {
        tb_printf("received RESEND, but there are no commands\n");
        return;
    }
    if (cmd->state != KBD_CMD_STATE_WAITING_RESP) {
        tb_printf("received RESEND on command %#x with incorrect state(expected %d, got %d)\n", cmd->cmd_byte, KBD_CMD_STATE_WAITING_RESP, cmd->state);
    } else {
        if ((0 < cmd->resend_count) && !cmd->no_retry) {
            tb_printf("received RESEND for command %#x (remaining retries: %d)\n", cmd->cmd_byte, cmd->resend_count);
            cmd->resend_count--;
            krnl::RESULT res = kbd_state->port->send_byte(cmd->cmd_byte);
            if (res != krnl::RESULT_OK) {
                tb_printf("failed to resend command %#x\n", cmd->cmd_byte);
                cmd->state = KBD_CMD_STATE_FAILED;
            }
        } else {
            tb_printf("command %#x failed\n", cmd->cmd_byte);
            cmd_finished(kbd_state, KBD_CMD_STATE_FAILED);
        }
    }
}

static void echo_received(u::kbd::KBD_STATE *kbd_state) {
    KBD_CMD *cmd = kbd_state->cmd_queue[kbd_state->cmd_queue.len() - 1];
    if (cmd == NULL) {
        tb_printf("received ECHO, but there are no commands\n");
        return;
    }
    if (cmd->state != KBD_CMD_STATE_WAITING_RESP) {
        tb_printf("received ECHO on command %#x with incorrect state(expected %d, got %d)\n", cmd->cmd_byte, KBD_CMD_STATE_WAITING_RESP, cmd->state);
    } else if (cmd->cmd_byte != CMD_ECHO) {
        tb_printf("received ECHO on command %#x which isn't ECHO\n", cmd->cmd_byte);
    } else {
        cmd_finished(kbd_state, KBD_CMD_STATE_SUCCESS);
    }
}

static void resp_byte_received(u::kbd::KBD_STATE *kbd_state, uint8_t byte) {
    KBD_CMD *cmd = kbd_state->cmd_queue[kbd_state->cmd_queue.len() - 1];
    if (cmd == NULL) {
        tb_printf("received response data, but there are no commands\n");
        return;
    }
    if (cmd->state != KBD_CMD_STATE_WAITING_RESP) {
        tb_printf("received response data on command %#x with incorrect state(expected %d, got %d)\n", cmd->cmd_byte, KBD_CMD_STATE_WAITING_RESP, cmd->state);
    } else {
        cmd->resp_data = byte;
        cmd_finished(kbd_state, KBD_CMD_STATE_SUCCESS);
    }
    kbd_state->input_state = KBD_INPUT_STATE_DEFAULT;
}

static void e0_ext_received(u::kbd::KBD_STATE *kbd_state, uint8_t byte) {
    kbd_state->input_state = KBD_INPUT_STATE_DEFAULT;
    switch (byte) {
    case 0xf0:
        kbd_state->input_state = KBD_INPUT_STATE_WAITING_E0_RELEASE;
        break;
    case 0x12:
        kbd_state->special_key_seq_flags |= FLAG_FAKELSHIFT_DOWN;
        check_printscreen_press(kbd_state);
        break;
    case 0x7c:
        kbd_state->special_key_seq_flags |= FLAG_FAKENUMPADMUL_DOWN;
        check_printscreen_press(kbd_state);
        break;
    default:
        key_pressed(kbd_state, lookup_scancode(KEYMAP_E0, sizeof(KEYMAP_E0) / sizeof(KEYMAP_E0[0]), byte));
        break;
    }
}

static void e0_release_received(u::kbd::KBD_STATE *kbd_state, uint8_t byte) {
    kbd_state->input_state = KBD_INPUT_STATE_DEFAULT;
    switch (byte) {
    case 0x12:
        kbd_state->special_key_seq_flags &= ~FLAG_FAKELSHIFT_DOWN;
        check_printscreen_release(kbd_state);
        break;
    case 0x7c:
        kbd_state->special_key_seq_flags &= ~FLAG_FAKENUMPADMUL_DOWN;
        check_printscreen_release(kbd_state);
        break;
    default:
        key_released(kbd_state, lookup_scancode(KEYMAP_E0, sizeof(KEYMAP_E0) / sizeof(KEYMAP_E0[0]), byte));
        break;
    }
}

static void e1_ext1_received(u::kbd::KBD_STATE *kbd_state, uint8_t byte) {
    kbd_state->input_state = KBD_INPUT_STATE_WAITING_E1EXT2;
    switch (byte) {
    case 0xf0:
        kbd_state->input_state = KBD_INPUT_STATE_WAITING_E1_RELEASE1;
        break;
    case 0x14:
        kbd_state->special_key_seq_flags |= FLAG_FAKELCTRL_DOWN;
        break;
    case 0x77:
        kbd_state->special_key_seq_flags |= FLAG_FAKENUMLOCK_DOWN;
        break;
    default:
        /* Unknown key */
        break;
    }
}

static void e1_release1_received(u::kbd::KBD_STATE *kbd_state, uint8_t byte) {
    kbd_state->input_state = KBD_INPUT_STATE_WAITING_E1EXT2;
    switch (byte) {
    case 0x14:
        kbd_state->special_key_seq_flags &= ~FLAG_FAKELCTRL_DOWN;
        break;
    case 0x77:
        kbd_state->special_key_seq_flags &= ~FLAG_FAKENUMLOCK_DOWN;
        break;
    default:
        /* Unknown key */
        break;
    }
}

static void e1_ext2_received(u::kbd::KBD_STATE *kbd_state, uint8_t byte) {
    kbd_state->input_state = KBD_INPUT_STATE_DEFAULT;
    switch (byte) {
    case 0xf0:
        kbd_state->input_state = KBD_INPUT_STATE_WAITING_E1_RELEASE2;
        break;
    case 0x14:
        kbd_state->special_key_seq_flags |= FLAG_FAKELCTRL_DOWN;
        check_pause_press(kbd_state);
        break;
    case 0x77:
        kbd_state->special_key_seq_flags |= FLAG_FAKENUMLOCK_DOWN;
        check_pause_press(kbd_state);
        break;
    default:
        report_bad_scancode(kbd_state);
        break;
    }
}

static void e1_release2_received(u::kbd::KBD_STATE *kbd_state, uint8_t byte) {
    kbd_state->input_state = KBD_INPUT_STATE_DEFAULT;
    switch (byte) {
    case 0x14:
        kbd_state->special_key_seq_flags &= ~FLAG_FAKELCTRL_DOWN;
        check_pause_release(kbd_state);
        break;
    case 0x77:
        kbd_state->special_key_seq_flags &= ~FLAG_FAKENUMLOCK_DOWN;
        check_pause_release(kbd_state);
        break;
    default:
        report_bad_scancode(kbd_state);
        break;
    }
}

static void normal_release_received(u::kbd::KBD_STATE *kbd_state, uint8_t byte) {
    kbd_state->input_state = KBD_INPUT_STATE_DEFAULT;
    key_released(kbd_state, lookup_scancode(KEYMAP_DEFAULT, sizeof(KEYMAP_DEFAULT) / sizeof(KEYMAP_DEFAULT[0]), byte));
}

static void scancode_first_byte_received(u::kbd::KBD_STATE *kbd_state, uint8_t byte) {
    switch (byte) {
    case 0xe0:
        kbd_state->input_state = KBD_INPUT_STATE_WAITING_E0EXT;
        break;
    case 0xe1:
        kbd_state->input_state = KBD_INPUT_STATE_WAITING_E1EXT1;
        break;
    case 0xf0:
        kbd_state->input_state = KBD_INPUT_STATE_WAITING_NORMAL_RELEASE;
        break;
    default:
        key_pressed(kbd_state, lookup_scancode(KEYMAP_DEFAULT, sizeof(KEYMAP_DEFAULT) / sizeof(KEYMAP_DEFAULT[0]), byte));
        break;
    }
}

/*
 * If the command sends back additional response bytes, set `resp_data_out` non-NULL
 * value where the result will be stored.
 */
static krnl::RESULT request_cmd(uint8_t *resp_data_out, u::kbd::KBD_STATE *kbd_state, uint8_t cmd_byte, bool no_retry, bool async) {
    krnl::RESULT res;
    bool is_queue_empty;

    tb_assert(kbd_state);
    /* async mode cannot be used to receive values */
    tb_assert(!async || (async && !resp_data_out));
    KBD_CMD *cmd = new (NOTHROW) KBD_CMD;
    if (cmd == NULL) {
        res = krnl::RESULT_ERR_NOT_ENOUGH_MEM;
        goto fail;
    }
    cmd->cmd_byte = cmd_byte;
    cmd->resend_count = MAX_RESEND_COUNT;
    cmd->no_retry = no_retry;
    cmd->async = async;
    cmd->expects_resp_data = resp_data_out != NULL;
    is_queue_empty = kbd_state->cmd_queue.len() == 0;
    cmd->state = KBD_CMD_STATE_QUEUED;
    if (resp_data_out) {
        *resp_data_out = 0;
    }
    if (is_queue_empty) {
        cmd->state = KBD_CMD_STATE_WAITING_RESP;
    }
    res = kbd_state->cmd_queue.insert(&cmd, 0);
    if (res != krnl::RESULT_OK) {
        goto fail;
    }
    if (is_queue_empty) {
        res = kbd_state->port->send_byte(cmd_byte);
        if (res != krnl::RESULT_OK) {
            kbd_state->cmd_queue.remove_by_idx(0);
            goto fail;
        }
    }
    if (!async) {
        while ((cmd->state != KBD_CMD_STATE_SUCCESS) && (cmd->state != KBD_CMD_STATE_FAILED)) {
            u::ps2::check_and_handle_irqs();
        }
        if (cmd->state == KBD_CMD_STATE_FAILED) {
            res = krnl::RESULT_ERR_IO;
            goto fail;
        }
        if (cmd->expects_resp_data) {
            tb_assert(resp_data_out != NULL);
            *resp_data_out = cmd->resp_data;
        }
        delete cmd;
    }
    res = krnl::RESULT_OK;
    goto out;
fail:
    delete cmd;
out:
    return res;
}

static krnl::RESULT echo(u::kbd::KBD_STATE *kbd_state, bool async) {
    return request_cmd(NULL, kbd_state, CMD_ECHO, false, async);
}

enum {
    LED_SCROLL = 1 << 0,
    LED_NUM = 1 << 1,
    LED_CAPS = 1 << 2
};

static krnl::RESULT set_led_state(u::kbd::KBD_STATE *kbd_state, uint8_t leds, bool async) {
    krnl::RESULT res;
    res = request_cmd(NULL, kbd_state, CMD_SETLEDS, false, async);
    if (res != krnl::RESULT_OK) {
        goto fail;
    }
    res = request_cmd(NULL, kbd_state, leds, true, async);
    if (res != krnl::RESULT_OK) {
        goto fail;
    }
    res = krnl::RESULT_OK;
    goto out;
fail:
out:
    return res;
}

static krnl::RESULT get_scancode_set(uint8_t *scancode_set_out, u::kbd::KBD_STATE *kbd_state) {
    tb_assert(scancode_set_out != NULL);
    krnl::RESULT res;
    res = request_cmd(NULL, kbd_state, CMD_SCANCODESET, false, false);
    if (res != krnl::RESULT_OK) {
        goto fail;
    }
    res = request_cmd(scancode_set_out, kbd_state, 0, true, false);
    if (res != krnl::RESULT_OK) {
        goto fail;
    }
    goto out;
fail:
out:
    return res;
}

static krnl::RESULT set_scancode_set(u::kbd::KBD_STATE *kbd_state, uint8_t set, bool async) {
    tb_assert(set != 0);
    krnl::RESULT res;
    res = request_cmd(NULL, kbd_state, CMD_SCANCODESET, false, async);
    if (res != krnl::RESULT_OK) {
        goto fail;
    }
    res = request_cmd(NULL, kbd_state, set, true, async);
    if (res != krnl::RESULT_OK) {
        goto fail;
    }
    goto out;
fail:
out:
    return res;
}

/******************************************************************************/

static tb::VECTOR<u::kbd::KBD_STATE *> s_kbds;

krnl::RESULT u::kbd::register_kbd(u::ps2::PORT &port) {
    krnl::RESULT res;
    bool is_registered = false;
    bool scancodes_supported[3] = {false, false, false};
    KBD_STATE *kbd_state = new (NOTHROW) KBD_STATE;
    if (kbd_state == NULL) {
        res = krnl::RESULT_ERR_NOT_ENOUGH_MEM;
        goto fail;
    }
    kbd_state->input_state = KBD_INPUT_STATE_DEFAULT;
    kbd_state->port = &port;
    kbd_state->special_key_seq_flags = 0;

    res = s_kbds.push(&kbd_state);
    if (res != krnl::RESULT_OK) {
        goto fail;
    }
    is_registered = true;

    tb_printf("kbd: testing echo\n");
    res = echo(kbd_state, false);
    if (res != krnl::RESULT_OK) {
        goto fail;
    }
    tb_printf("kbd: resetting leds\n");
    res = set_led_state(kbd_state, 0, false);
    if (res != krnl::RESULT_OK) {
        goto fail;
    }

    for (uint8_t set = 1; set <= 3; set++) {
        scancodes_supported[set - 1] = false;
        krnl::RESULT res = set_scancode_set(kbd_state, set, false);
        if (res != krnl::RESULT_OK) {
            tb_printf("kbd: scancode set %u test failed: set command error\n", set);
            continue;
        }
        uint8_t current_set;
        res = get_scancode_set(&current_set, kbd_state);
        if (res != krnl::RESULT_OK) {
            tb_printf("kbd: scancode set %u test failed: get command error\n", set);
            continue;
        }
        if (current_set != set) {
            tb_printf("kbd: scancode set %u test failed: got scancode set %u\n", set, current_set);
        } else {
            scancodes_supported[set - 1] = true;
        }
    }
    if (!scancodes_supported[1]) {
        tb_printf("kbd: WARNING: scancode set 2 does not seem to be supported.\n");
    }
    tb_printf("kbd: configuring scancode set\n");
    {
        krnl::RESULT res = set_scancode_set(kbd_state, 2, false);
        if (res != krnl::RESULT_OK) {
            tb_printf("kbd: WARNING: couldn't set scancode set to 2.\n");
        }
    }
    /* We can't undo kbd_register as of writing this code, so no further errors are allowed. */
    goto out;
fail:
    if (is_registered) {
        for (long i = 0; i < s_kbds.len(); i++) {
            if (s_kbds[i] == kbd_state) {
                s_kbds.remove_by_idx(i);
                break;
            }
        }
    }
    delete kbd_state;
out:
    return res;
}
krnl::RESULT u::kbd::ps2_byte_received(u::ps2::PORT &port, uint8_t byte) {
    KBD_STATE *kbd_state = NULL;
    for (long i = 0; i < s_kbds.len(); i++) {
        if (s_kbds[i]->port == &port) {
            kbd_state = s_kbds[i];
        }
    }
    if (kbd_state == NULL) {
        return krnl::RESULT_OK;
    }
    if (kbd_state->input_state == KBD_INPUT_STATE_DEFAULT) {
        kbd_state->next_scancode_byte_idx = 0;
    }
    kbd_state->scancode_bytes[kbd_state->next_scancode_byte_idx] = byte;
    kbd_state->next_scancode_byte_idx++;

    switch (byte) {
    case u::ps2::RESP_ACK: {
        ack_received(kbd_state);
        goto out;
    }
    case u::ps2::RESP_RESEND: {
        resend_received(kbd_state);
        goto out;
    }
    case CMD_ECHO: {
        echo_received(kbd_state);
        goto out;
    }
    default:
        break;
    }
    switch (kbd_state->input_state) {
    case KBD_INPUT_STATE_WAITING_RESP_DATA:
        resp_byte_received(kbd_state, byte);
        break;
    case KBD_INPUT_STATE_WAITING_E0EXT:
        e0_ext_received(kbd_state, byte);
        break;
    case KBD_INPUT_STATE_WAITING_E0_RELEASE:
        e0_release_received(kbd_state, byte);
        break;
    case KBD_INPUT_STATE_WAITING_E1EXT1:
        e1_ext1_received(kbd_state, byte);
        break;
    case KBD_INPUT_STATE_WAITING_E1_RELEASE1:
        e1_release1_received(kbd_state, byte);
        break;
    case KBD_INPUT_STATE_WAITING_E1EXT2:
        e1_ext2_received(kbd_state, byte);
        break;
    case KBD_INPUT_STATE_WAITING_E1_RELEASE2:
        e1_release2_received(kbd_state, byte);
        break;
    case KBD_INPUT_STATE_WAITING_NORMAL_RELEASE:
        normal_release_received(kbd_state, byte);
        break;
    case KBD_INPUT_STATE_DEFAULT:
        scancode_first_byte_received(kbd_state, byte);
        break;
    }
out:
    return krnl::RESULT_OK;
}

static tb::QUEUE<u::kbd::KEY_EVENT> s_event_queue;
static uint16_t s_kbd_mod_and_lock_flags;
/* TODO: Use bitmap instead? */
static bool s_keysdown[u::kbd::KEY_COUNT];

enum {
    KEYMAP_FLAG_SHIFT = 1U << 0,
    KEYMAP_FLAG_CAPSLOCK = 1U << 1,
    KEYMAP_FLAG_NUMLOCK = 1U << 2
};

struct KEYMAP_ENTRY {
    u::kbd::KEY key_when_numlock_off;
    char ch, shifted_ch;
    uint8_t modifier_flags;
};

/* KEY_CHAR_WITH_CAPSLOCK implies KEY_CHAR_WITH_SHIFT as well. */
#define KEY_NOCHAR() \
    { u::kbd::KEY_INVALID, 0, 0, 0 }
#define KEY_CHAR(_ch) \
    { u::kbd::KEY_INVALID, (_ch), (_ch), 0 }
#define KEY_CHAR_WITH_SHIFT(_ch, _shifted_ch) \
    { u::kbd::KEY_INVALID, (_ch), (_shifted_ch), KEYMAP_FLAG_SHIFT }
#define KEY_CHAR_WITH_CAPSLOCK(_ch, _shifted_ch) \
    { u::kbd::KEY_INVALID, (_ch), (_shifted_ch), KEYMAP_FLAG_SHIFT | KEYMAP_FLAG_CAPSLOCK }
#define KEY_CHAR_WITH_NUMLOCK(_key_when_numlock_off, _ch) \
    { (_key_when_numlock_off), (_ch), (_ch), KEYMAP_FLAG_NUMLOCK }

static KEYMAP_ENTRY const KEYMAP[u::kbd::KEY_COUNT] = {
    KEY_NOCHAR(),                                      /* KEY_INVALID */
    KEY_NOCHAR(),                                      /* KEY_ESCAPE */
    KEY_NOCHAR(),                                      /* KEY_F1 */
    KEY_NOCHAR(),                                      /* KEY_F2 */
    KEY_NOCHAR(),                                      /* KEY_F3 */
    KEY_NOCHAR(),                                      /* KEY_F4 */
    KEY_NOCHAR(),                                      /* KEY_F5 */
    KEY_NOCHAR(),                                      /* KEY_F6 */
    KEY_NOCHAR(),                                      /* KEY_F7 */
    KEY_NOCHAR(),                                      /* KEY_F8 */
    KEY_NOCHAR(),                                      /* KEY_F9 */
    KEY_NOCHAR(),                                      /* KEY_F10 */
    KEY_NOCHAR(),                                      /* KEY_F11 */
    KEY_NOCHAR(),                                      /* KEY_F12 */
    KEY_NOCHAR(),                                      /* KEY_PRINT_SCREEN */
    KEY_NOCHAR(),                                      /* KEY_SCROLL_LOCK */
    KEY_NOCHAR(),                                      /* KEY_PAUSE */
    KEY_CHAR_WITH_SHIFT('`', '~'),                     /* KEY_BACK_TICK */
    KEY_CHAR_WITH_SHIFT('1', '!'),                     /* KEY_1 */
    KEY_CHAR_WITH_SHIFT('2', '@'),                     /* KEY_2 */
    KEY_CHAR_WITH_SHIFT('3', '#'),                     /* KEY_3 */
    KEY_CHAR_WITH_SHIFT('4', '$'),                     /* KEY_4 */
    KEY_CHAR_WITH_SHIFT('5', '%'),                     /* KEY_5 */
    KEY_CHAR_WITH_SHIFT('6', '^'),                     /* KEY_6 */
    KEY_CHAR_WITH_SHIFT('7', '&'),                     /* KEY_7 */
    KEY_CHAR_WITH_SHIFT('8', '*'),                     /* KEY_8 */
    KEY_CHAR_WITH_SHIFT('9', '('),                     /* KEY_9 */
    KEY_CHAR_WITH_SHIFT('0', ')'),                     /* KEY_0 */
    KEY_CHAR_WITH_SHIFT('-', '_'),                     /* KEY_MINUS */
    KEY_CHAR_WITH_SHIFT('=', '+'),                     /* KEY_EQUALS */
    KEY_CHAR('\b'),                                    /* KEY_BACKSPACE */
    KEY_CHAR('\t'),                                    /* KEY_TAB */
    KEY_CHAR_WITH_CAPSLOCK('q', 'Q'),                  /* KEY_Q */
    KEY_CHAR_WITH_CAPSLOCK('w', 'W'),                  /* KEY_W */
    KEY_CHAR_WITH_CAPSLOCK('e', 'E'),                  /* KEY_E */
    KEY_CHAR_WITH_CAPSLOCK('r', 'R'),                  /* KEY_R */
    KEY_CHAR_WITH_CAPSLOCK('t', 'T'),                  /* KEY_T */
    KEY_CHAR_WITH_CAPSLOCK('y', 'Y'),                  /* KEY_Y */
    KEY_CHAR_WITH_CAPSLOCK('u', 'U'),                  /* KEY_U */
    KEY_CHAR_WITH_CAPSLOCK('i', 'I'),                  /* KEY_I */
    KEY_CHAR_WITH_CAPSLOCK('o', 'O'),                  /* KEY_O */
    KEY_CHAR_WITH_CAPSLOCK('p', 'P'),                  /* KEY_P */
    KEY_CHAR_WITH_SHIFT('[', '{'),                     /* KEY_OPEN_BRACKET */
    KEY_CHAR_WITH_SHIFT(']', '}'),                     /* KEY_CLOSE_BRACKET */
    KEY_CHAR_WITH_SHIFT('\\', '|'),                    /* KEY_BASKSLASH */
    KEY_NOCHAR(),                                      /* KEY_CAPS_LOCK */
    KEY_CHAR_WITH_CAPSLOCK('a', 'A'),                  /* KEY_A */
    KEY_CHAR_WITH_CAPSLOCK('s', 'S'),                  /* KEY_S */
    KEY_CHAR_WITH_CAPSLOCK('d', 'D'),                  /* KEY_D */
    KEY_CHAR_WITH_CAPSLOCK('f', 'F'),                  /* KEY_F */
    KEY_CHAR_WITH_CAPSLOCK('g', 'G'),                  /* KEY_G */
    KEY_CHAR_WITH_CAPSLOCK('h', 'H'),                  /* KEY_H */
    KEY_CHAR_WITH_CAPSLOCK('j', 'J'),                  /* KEY_J */
    KEY_CHAR_WITH_CAPSLOCK('k', 'K'),                  /* KEY_K */
    KEY_CHAR_WITH_CAPSLOCK('l', 'L'),                  /* KEY_L */
    KEY_CHAR_WITH_SHIFT(';', ':'),                     /* KEY_SEMICOLON */
    KEY_CHAR_WITH_SHIFT('\'', '"'),                    /* KEY_QUOTE */
    KEY_CHAR('\n'),                                    /* KEY_ENTER */
    KEY_NOCHAR(),                                      /* KEY_LSHIFT */
    KEY_CHAR_WITH_CAPSLOCK('z', 'Z'),                  /* KEY_Z */
    KEY_CHAR_WITH_CAPSLOCK('x', 'X'),                  /* KEY_X */
    KEY_CHAR_WITH_CAPSLOCK('c', 'C'),                  /* KEY_C */
    KEY_CHAR_WITH_CAPSLOCK('v', 'V'),                  /* KEY_V */
    KEY_CHAR_WITH_CAPSLOCK('b', 'B'),                  /* KEY_B */
    KEY_CHAR_WITH_CAPSLOCK('n', 'N'),                  /* KEY_N */
    KEY_CHAR_WITH_CAPSLOCK('m', 'M'),                  /* KEY_M */
    KEY_CHAR_WITH_SHIFT(',', '<'),                     /* KEY_COMMA */
    KEY_CHAR_WITH_SHIFT('.', '>'),                     /* KEY_DOT */
    KEY_CHAR_WITH_SHIFT('/', '?'),                     /* KEY_SLASH */
    KEY_NOCHAR(),                                      /* KEY_RSHIFT */
    KEY_NOCHAR(),                                      /* KEY_LCTRL */
    KEY_NOCHAR(),                                      /* KEY_LSUPER */
    KEY_NOCHAR(),                                      /* KEY_LALT */
    KEY_CHAR(' '),                                     /* KEY_SPACE */
    KEY_NOCHAR(),                                      /* KEY_RALT */
    KEY_NOCHAR(),                                      /* KEY_RSUPER */
    KEY_NOCHAR(),                                      /* KEY_MENU */
    KEY_NOCHAR(),                                      /* KEY_RCTRL */
    KEY_NOCHAR(),                                      /* KEY_INSERT */
    KEY_NOCHAR(),                                      /* KEY_DELETE */
    KEY_NOCHAR(),                                      /* KEY_HOME */
    KEY_NOCHAR(),                                      /* KEY_END */
    KEY_NOCHAR(),                                      /* KEY_PAGE_UP */
    KEY_NOCHAR(),                                      /* KEY_PAGE_DOWN */
    KEY_NOCHAR(),                                      /* KEY_UP */
    KEY_NOCHAR(),                                      /* KEY_DOWN */
    KEY_NOCHAR(),                                      /* KEY_LEFT */
    KEY_NOCHAR(),                                      /* KEY_RIGHT */
    KEY_NOCHAR(),                                      /* KEY_NUM_LOCK */
    KEY_CHAR('/'),                                     /* KEY_NUMPAD_DIV */
    KEY_CHAR('*'),                                     /* KEY_NUMPAD_MUL */
    KEY_CHAR('-'),                                     /* KEY_NUMPAD_SUB */
    KEY_CHAR_WITH_NUMLOCK(u::kbd::KEY_HOME, '7'),      /* KEY_NUMPAD_7 */
    KEY_CHAR_WITH_NUMLOCK(u::kbd::KEY_UP, '8'),        /* KEY_NUMPAD_8 */
    KEY_CHAR_WITH_NUMLOCK(u::kbd::KEY_PAGE_UP, '9'),   /* KEY_NUMPAD_9 */
    KEY_CHAR_WITH_NUMLOCK(u::kbd::KEY_LEFT, '4'),      /* KEY_NUMPAD_4 */
    KEY_CHAR_WITH_NUMLOCK(u::kbd::KEY_INVALID, '5'),   /* KEY_NUMPAD_5 */
    KEY_CHAR_WITH_NUMLOCK(u::kbd::KEY_RIGHT, '6'),     /* KEY_NUMPAD_6 */
    KEY_CHAR('+'),                                     /* KEY_NUMPAD_ADD */
    KEY_CHAR_WITH_NUMLOCK(u::kbd::KEY_END, '1'),       /* KEY_NUMPAD_1 */
    KEY_CHAR_WITH_NUMLOCK(u::kbd::KEY_DOWN, '2'),      /* KEY_NUMPAD_2 */
    KEY_CHAR_WITH_NUMLOCK(u::kbd::KEY_PAGE_DOWN, '3'), /* KEY_NUMPAD_3 */
    KEY_CHAR_WITH_NUMLOCK(u::kbd::KEY_INSERT, '0'),    /* KEY_NUMPAD_0 */
    KEY_CHAR('.'),                                     /* KEY_NUMPAD_POINT */
    KEY_CHAR('\n'),                                    /* KEY_NUMPAD_ENTER */
};

#undef KEY_NOCHAR
#undef KEY_CHAR
#undef KEY_CHAR_WITH_SHIFT
#undef KEY_WITH_NUMLOCK
#undef KEY_CHAR_WITH_NUMLOCK

static void update_leds(void) {
    bool scroll = s_kbd_mod_and_lock_flags & u::kbd::FLAG_LOCK_SCROLL;
    bool caps = s_kbd_mod_and_lock_flags & u::kbd::FLAG_LOCK_CAPS;
    bool num = s_kbd_mod_and_lock_flags & u::kbd::FLAG_LOCK_NUM;
    uint8_t led_state = 0;
    if (scroll) {
        led_state |= LED_SCROLL;
    }
    if (caps) {
        led_state |= LED_CAPS;
    }
    if (num) {
        led_state |= LED_NUM;
    }
    for (long i = 0; i < s_kbds.len(); i++) {
        krnl::RESULT res = set_led_state(s_kbds[i], led_state, true);
        if (res != krnl::RESULT_OK) {
            tb_printf("kbd: failed to update LEDs for keyboard %ld (error %#x)\n", i, res);
        }
    }
}

static void release_all_keys_except(u::kbd::KEY except) {
    for (size_t key = 1; key < u::kbd::KEY_COUNT; key++) {
        if (key == except) {
            continue;
        }
        if (s_keysdown[key]) {
            kbd_key_released(static_cast<u::kbd::KEY>(key));
        }
    }
}

bool u::kbd::pull_event(u::kbd::KEY_EVENT *event_out) {
    return s_event_queue.dequeue(event_out);
}

static void kbd_key_pressed(u::kbd::KEY key) {
    struct KEYMAP_ENTRY const *entry = &KEYMAP[key];
    switch (key) {
    /* Modifier key except for lock keys, like Shift and Alt. */
    case u::kbd::KEY_LSHIFT:
        s_kbd_mod_and_lock_flags |= u::kbd::FLAG_MOD_LSHIFT;
        break;
    case u::kbd::KEY_RSHIFT:
        s_kbd_mod_and_lock_flags |= u::kbd::FLAG_MOD_RSHIFT;
        break;
    case u::kbd::KEY_LCTRL:
        s_kbd_mod_and_lock_flags |= u::kbd::FLAG_MOD_LCTRL;
        break;
    case u::kbd::KEY_RCTRL:
        s_kbd_mod_and_lock_flags |= u::kbd::FLAG_MOD_RCTRL;
        break;
    case u::kbd::KEY_LALT:
        s_kbd_mod_and_lock_flags |= u::kbd::FLAG_MOD_LALT;
        break;
    case u::kbd::KEY_RALT:
        s_kbd_mod_and_lock_flags |= u::kbd::FLAG_MOD_RALT;
        break;
    case u::kbd::KEY_LSUPER:
        s_kbd_mod_and_lock_flags |= u::kbd::FLAG_MOD_LSUPER;
        break;
    case u::kbd::KEY_RSUPER:
        s_kbd_mod_and_lock_flags |= u::kbd::FLAG_MOD_RSUPER;
        break;
    /* Lock keys(Capslock, Numlock...) */
    case u::kbd::KEY_CAPS_LOCK:
        s_kbd_mod_and_lock_flags ^= u::kbd::FLAG_LOCK_CAPS;
        update_leds();
        break;
    case u::kbd::KEY_NUM_LOCK:
        s_kbd_mod_and_lock_flags ^= u::kbd::FLAG_LOCK_NUM;
        update_leds();
        release_all_keys_except(u::kbd::KEY_NUM_LOCK);
        break;
    case u::kbd::KEY_SCROLL_LOCK:
        s_kbd_mod_and_lock_flags ^= u::kbd::FLAG_LOCK_SCROLL;
        update_leds();
        break;
    default:
        break;
    }
    u::kbd::KEY key_to_report = key;
    char ch = entry->ch;
    if ((entry->modifier_flags & KEYMAP_FLAG_NUMLOCK) && !(s_kbd_mod_and_lock_flags & u::kbd::FLAG_LOCK_NUM)) {
        key_to_report = entry->key_when_numlock_off;
        ch = 0;
    } else if (
        ((entry->modifier_flags & KEYMAP_FLAG_CAPSLOCK) && (s_kbd_mod_and_lock_flags & u::kbd::FLAG_LOCK_CAPS)) ||
        ((entry->modifier_flags & KEYMAP_FLAG_SHIFT) && (s_kbd_mod_and_lock_flags & u::kbd::FLAG_MOD_SHIFT))) {
        ch = entry->shifted_ch;
    }
    s_keysdown[key] = true;
    if (key_to_report != u::kbd::KEY_INVALID) {
        u::kbd::KEY_EVENT event;
        event.ch = ch;
        event.is_down = true;
        event.key = key_to_report;
        s_event_queue.enqueue(event);
    }
}

static void kbd_key_released(u::kbd::KEY key) {
    struct KEYMAP_ENTRY const *entry = &KEYMAP[key];
    switch (key) {
    /* Modifier key except for lock keys, like Shift and Alt. */
    case u::kbd::KEY_LSHIFT:
        s_kbd_mod_and_lock_flags &= ~u::kbd::FLAG_MOD_LSHIFT;
        break;
    case u::kbd::KEY_RSHIFT:
        s_kbd_mod_and_lock_flags &= ~u::kbd::FLAG_MOD_RSHIFT;
        break;
    case u::kbd::KEY_LCTRL:
        s_kbd_mod_and_lock_flags &= ~u::kbd::FLAG_MOD_LCTRL;
        break;
    case u::kbd::KEY_RCTRL:
        s_kbd_mod_and_lock_flags &= ~u::kbd::FLAG_MOD_RCTRL;
        break;
    case u::kbd::KEY_LALT:
        s_kbd_mod_and_lock_flags &= ~u::kbd::FLAG_MOD_LALT;
        break;
    case u::kbd::KEY_RALT:
        s_kbd_mod_and_lock_flags &= ~u::kbd::FLAG_MOD_RALT;
        break;
    case u::kbd::KEY_LSUPER:
        s_kbd_mod_and_lock_flags &= ~u::kbd::FLAG_MOD_LSUPER;
        break;
    case u::kbd::KEY_RSUPER:
        s_kbd_mod_and_lock_flags &= ~u::kbd::FLAG_MOD_RSUPER;
        break;
    default:
        break;
    }
    u::kbd::KEY key_to_report = key;
    char ch = entry->ch;
    if ((entry->modifier_flags & KEYMAP_FLAG_NUMLOCK) && !(s_kbd_mod_and_lock_flags & u::kbd::FLAG_LOCK_NUM)) {
        key_to_report = entry->key_when_numlock_off;
        ch = 0;
    } else if (
        ((entry->modifier_flags & KEYMAP_FLAG_CAPSLOCK) && (s_kbd_mod_and_lock_flags & u::kbd::FLAG_LOCK_CAPS)) ||
        ((entry->modifier_flags & KEYMAP_FLAG_SHIFT) && (s_kbd_mod_and_lock_flags & u::kbd::FLAG_MOD_SHIFT))) {
        ch = entry->shifted_ch;
    }
    if (!s_keysdown[key]) {
        return;
    }
    s_keysdown[key] = false;
    if (key_to_report != u::kbd::KEY_INVALID) {
        u::kbd::KEY_EVENT event;
        event.ch = ch;
        event.is_down = false;
        event.key = key_to_report;
        s_event_queue.enqueue(event);
    }
}

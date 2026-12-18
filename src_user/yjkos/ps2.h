// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#pragma once
#include <kernel/result.h>
#include <stdint.h>
#include <stdbool.h>

typedef struct KBD_STATE KBD_STATE;
typedef struct PS2_PORT {
    uint8_t port_num;
} PS2_PORT;

enum {
    PS2_RESP_ACK = 0xfa,
    PS2_RESP_RESEND = 0xfe
};

bool ps2_port_is_byte_available(PS2_PORT const *self);
RESULT ps2_port_send_byte(PS2_PORT *self, uint8_t byte);
void ps2_init(void);
void ps2_check_and_handle_irqs(void);

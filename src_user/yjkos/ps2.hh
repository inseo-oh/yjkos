/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

#ifndef USER_YJKOS_PS2_H__
#define USER_YJKOS_PS2_H__
#include <kernel/result.hh>
#include <stdint.h>

namespace u {

namespace kbd {

struct KBD_STATE;

}

namespace ps2 {

struct PORT {
    uint8_t port_num;

    bool is_byte_available(void);

    krnl::RESULT send_byte(uint8_t byte);
};

enum {
    RESP_ACK = 0xfa,
    RESP_RESEND = 0xfe
};

void init(void);
void check_and_handle_irqs(void);

} /* namespace ps2 */

} /* namespace u */

#endif

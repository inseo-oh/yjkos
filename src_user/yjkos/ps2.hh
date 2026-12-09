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

struct CONTEXT;

}

namespace ps2 {

/** Represents one PS/2 controller port. */
struct PORT {
    uint8_t port_idx; /**< PS/2 controller port number: 0 for the first port or 1 for the second. */

    /**
     * Checks whether this port has a valid byte waiting in the controller output buffer.
     * Bytes for the other port are left in the buffer; bytes with parity or timeout errors
     * are discarded.
     * @return `true` if a valid byte for this port is available.
     */
    bool is_byte_available(void);

    /**
     * Sends a byte to this PS/2 port.
     * @param byte Byte to send.
     * @return `krnl::RESULT_OK` on success, or an error if the controller does not become ready.
     */
    krnl::RESULT send_byte(uint8_t byte);
};

enum {
    RESPONSE_ACK = 0xfa,
    RESPONSE_RESEND = 0xfe
};

/** Initializes the PS/2 device support. */
void init(void);
void check_and_handle_irqs(void);

} /* namespace ps2 */

} /* namespace u */

#endif

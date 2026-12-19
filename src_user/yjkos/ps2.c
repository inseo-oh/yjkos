// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include "ps2.h"
#include "kbd.h"
#include "msg.h"
#include <kernel/result.h>
#include <toolbox/heap.h>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.h>
#include <toolbox/base.h>
#include <user/syscall.h>
#include <vector.h>

static MSG msg = {.prefix_ = "ps2"};

enum {
    PS2_TIMEOUT_MS = 200,

    DATA_PORT = 0x60,
    STATUS_PORT = 0x64, // Read only
    CMD_PORT = 0x64,    // Write only

    // PS/2 controller commands
    CMD_READ_CTRL_CONFIG = 0x20,
    CMD_WRITE_CTRL_CONFIG = 0x60,
    CMD_DISABLE_PORT1 = 0xa7,
    CMD_ENABLE_PORT1 = 0xa8,
    CMD_TEST_PORT1 = 0xa9,
    CMD_TEST_CTRL = 0xaa,
    CMD_TEST_PORT0 = 0xab,
    CMD_DISABLE_PORT0 = 0xad,
    CMD_ENABLE_PORT0 = 0xae,
    CMD_WRITE_PORT1 = 0xd4,

    IRQ_PORT0 = 1,
    IRQ_PORT1 = 12,

    // PS/2 controller configuration
    CONFIG_FLAG_PORT0_INT = 1U << 0,
    CONFIG_FLAG_PORT1_INT = 1U << 1,
    CONFIG_FLAG_SYS = 1U << 2,
    CONFIG_FLAG_PORT0_CLK_OFF = 1U << 4,
    CONFIG_FLAG_PORT1_CLK_OFF = 1U << 5,
    CONFIG_FLAG_PORT0_TRANS = 1U << 6,

    // PS/2 controller status
    STATUS_FLAG_OUTBUF_FULL = 1U << 0,
    STATUS_FLAG_INBUF_FULL = 1U << 1,
    STATUS_FLAG_SYS = 1U << 2,
    STATUS_FLAG_CMD_DATA = 1U << 3,
    STATUS_TIMEOUT_ERR = 1U << 6,
    STATUS_PARITY_ERR = 1U << 7,
    STATUS_FLAG_PORT1_DATA = 1U << 5
};

bool ps2_port_is_byte_available(PS2_PORT const *self) {
    assert(self->port_num < 2);
    uint8_t status = syscall_io_in8(STATUS_PORT);
    if (!(status & STATUS_FLAG_OUTBUF_FULL)) {
        return false;
    }
    bool from_port1 = (status & STATUS_FLAG_PORT1_DATA) != 0;
    if (status & (STATUS_TIMEOUT_ERR | STATUS_PARITY_ERR)) {
        syscall_io_in8(DATA_PORT); // Drain the bad byte.
        return false;
    }
    if (from_port1 != (self->port_num == 1)) {
        // Leave the byte for the other port to receive.
        return false;
    }
    return true;
}

static RESULT wait_for_recv(void) {
    uint64_t start_ms = syscall_get_uptime_ms();
    bool timeout = true;
    while ((syscall_get_uptime_ms() - start_ms) < PS2_TIMEOUT_MS) {
        uint8_t status = syscall_io_in8(STATUS_PORT);
        if (!(status & STATUS_FLAG_OUTBUF_FULL)) {
            continue;
        }
        if (status & (STATUS_TIMEOUT_ERR | STATUS_PARITY_ERR)) {
            syscall_io_in8(DATA_PORT); // Drain the bad byte.
            return RESULT_ERR_IO;
        }
        if (status & STATUS_FLAG_PORT1_DATA) {
            syscall_io_in8(DATA_PORT); // Discard device data while awaiting a controller response.
            continue;
        }
        timeout = false;
        break;
    }
    if (timeout) {
        msg("Receive wait timeout");
        return RESULT_ERR_IO;
    }
    return RESULT_OK;
}
static RESULT wait_for_send(void) {
    uint64_t start_ms = syscall_get_uptime_ms();
    bool timeout = true;
    while ((syscall_get_uptime_ms() - start_ms) < PS2_TIMEOUT_MS) {
        uint8_t ctrl_status = syscall_io_in8(STATUS_PORT);
        if (!(ctrl_status & STATUS_FLAG_INBUF_FULL)) {
            timeout = false;
            break;
        }
    }
    if (timeout) {
        msg("Send wait timeout");
        return RESULT_ERR_IO;
    }
    return RESULT_OK;
}
static RESULT recv_from_ctrl(uint8_t *byte_out) {
    RESULT res = wait_for_recv();
    if (res) {
        return res;
    }
    *byte_out = syscall_io_in8(DATA_PORT);
    return RESULT_OK;
}
static RESULT send_to_ctrl(uint8_t cmd) {
    RESULT res = wait_for_send();
    if (res != RESULT_OK) {
        return res;
    }
    syscall_io_out8(CMD_PORT, cmd);
    return RESULT_OK;
}
static RESULT send_data_to_ctrl(uint8_t data) {
    RESULT res = wait_for_send();
    if (res != RESULT_OK) {
        return res;
    }
    syscall_io_out8(DATA_PORT, data);
    return RESULT_OK;
}
RESULT ps2_port_send_byte(PS2_PORT *self, uint8_t byte) {
    assert(self->port_num < 2);
    if (self->port_num == 1) {
        RESULT res = send_to_ctrl(CMD_WRITE_PORT1);
        if (res != RESULT_OK) {
            return res;
        }
    }
    RESULT res = send_data_to_ctrl(byte);
    if (res != RESULT_OK) {
        return res;
    }
    return RESULT_OK;
}

static RESULT register_port(PS2_PORT *port);
static RESULT discovered_port(size_t port_idx) {
    assert(port_idx < 2);
    RESULT res;
    PS2_PORT *port = heap_malloc(sizeof(PS2_PORT));
    if (port == NULL) {
        res = RESULT_ERR_NOT_ENOUGH_MEM;
        goto out;
    }
    port->port_num = port_idx;
    uint8_t enable_cmd;
    if (port_idx == 0) {
        enable_cmd = CMD_ENABLE_PORT0;
    } else {
        enable_cmd = CMD_ENABLE_PORT1;
    }
    res = send_to_ctrl(enable_cmd);
    if (res != RESULT_OK) {
        goto out;
    }
    res = register_port(port);
    heap_free(port);
    if (res != RESULT_OK) {
        uint8_t disable_cmd;
        if (port_idx == 0) {
            disable_cmd = CMD_DISABLE_PORT0;
        } else {
            disable_cmd = CMD_DISABLE_PORT1;
        }
        RESULT disable_port_result = send_to_ctrl(disable_cmd);
        if (disable_port_result != RESULT_OK) {
            msg("Port %d couldn't be disabled(Error %x: %s)", port_idx, res, strerror(res));
        }
        goto out;
    }
    // We can't undo register_port as of writing this code, so no further
    // errors are allowed.
    res = RESULT_OK;
    goto out;
out:
    return res;
}

static RESULT disable_all(void) {
    RESULT res;

    res = send_to_ctrl(CMD_DISABLE_PORT0);
    if (res != RESULT_OK) {
        return res;
    }
    res = send_to_ctrl(CMD_DISABLE_PORT1);
    if (res != RESULT_OK) {
        return res;
    }
    return RESULT_OK;
}

static void empty_output_buf(void) {
    while (syscall_io_in8(STATUS_PORT) & STATUS_FLAG_OUTBUF_FULL) {
        syscall_io_in8(DATA_PORT);
    }
}

static RESULT read_ctrl_config(uint8_t *ctrl_config_out) {
    RESULT res;
    uint8_t ctrl_config = 0;
    res = send_to_ctrl(CMD_READ_CTRL_CONFIG);
    if (res != RESULT_OK) {
        goto out;
    }
    res = recv_from_ctrl(&ctrl_config);
    if (res != RESULT_OK) {
        goto out;
    }
out:
    *ctrl_config_out = ctrl_config;
    return res;
}

static RESULT write_ctrl_config(uint8_t ctrl_config) {
    RESULT res;
    res = send_to_ctrl(CMD_WRITE_CTRL_CONFIG);
    if (res != RESULT_OK) {
        goto out;
    }
    res = send_data_to_ctrl(ctrl_config);
    if (res != RESULT_OK) {
        goto out;
    }
out:
    return res;
}

static RESULT init_port0_config(void) {
    RESULT res;
    uint8_t ctrl_config;
    res = read_ctrl_config(&ctrl_config);
    if (res != RESULT_OK) {
        return res;
    }
    ctrl_config &= ~(CONFIG_FLAG_PORT0_INT | CONFIG_FLAG_PORT0_TRANS | CONFIG_FLAG_PORT0_CLK_OFF);
    res = write_ctrl_config(ctrl_config);
    if (res != RESULT_OK) {
        return res;
    }
    return RESULT_OK;
}

static RESULT init_port1_config(void) {
    RESULT res;
    uint8_t ctrl_config;

    res = send_to_ctrl(CMD_ENABLE_PORT1);
    if (res != RESULT_OK) {
        return res;
    }
    res = read_ctrl_config(&ctrl_config);
    if (res != RESULT_OK) {
        return res;
    }
    if (ctrl_config & CONFIG_FLAG_PORT1_CLK_OFF) {
        return RESULT_ERR_IO;
    }

    res = send_to_ctrl(CMD_DISABLE_PORT1);
    if (res != RESULT_OK) {
        return res;
    }
    res = read_ctrl_config(&ctrl_config);
    if (res != RESULT_OK) {
        return res;
    }
    ctrl_config &= ~(CONFIG_FLAG_PORT1_INT | CONFIG_FLAG_PORT1_CLK_OFF);
    res = write_ctrl_config(ctrl_config);
    if (res != RESULT_OK) {
        return res;
    }
    return RESULT_OK;
}

static RESULT ctrl_self_test(void) {
    RESULT res;
    res = send_to_ctrl(CMD_TEST_CTRL);
    if (res != RESULT_OK) {
        return res;
    }
    uint8_t resp;
    res = recv_from_ctrl(&resp);
    if (res != RESULT_OK) {
        return res;
    }
    if (resp != 0x55) {
        msg("Controller self test failed(response: %#x)", resp);
        res = RESULT_ERR_IO;
        return res;
    }
    return RESULT_OK;
}

static RESULT port_self_test(int port) {
    uint8_t cmd = 0;
    uint8_t resp;
    RESULT res;

    switch (port) {
    case 0:
        cmd = CMD_TEST_PORT0;
        break;
    case 1:
        cmd = CMD_TEST_PORT1;
        break;
    default:
        assert(false);
    }
    res = send_to_ctrl(cmd);
    if (res != RESULT_OK) {
        return res;
    }
    res = recv_from_ctrl(&resp);
    if (res != RESULT_OK) {
        return res;
    }
    if (resp != 0x00) {
        msg("Port %d self test failed(response: %#x)", port, resp);
        return RESULT_ERR_IO;
    }
    return RESULT_OK;
}

static void init_ctrl(void) {
    RESULT res;
    bool any_ok;
    bool port_ok[] = {true, true};
    int port_count;

    // https://wiki.osdev.org/%228042%22_PS/2_Controller#Initialising_the_PS/2_Controller

    // Disable PS/2 devices ================================================*===
    res = disable_all();
    if (res != RESULT_OK) {
        goto fail;
    }
    // Empty the output buffer =================================================
    empty_output_buf();

    // Reconfigure controller (Only configure port 0) ==========================
    uint8_t ctrl_config;
    res = init_port0_config();
    if (res != RESULT_OK) {
        goto fail;
    }

    // Run self-test ===========================================================
    res = ctrl_self_test();
    if (res != RESULT_OK) {
        goto fail;
    }

    // Self-test may have resetted the controller, so we reconfigure Port 0 again.
    res = init_port0_config();
    if (res != RESULT_OK) {
        goto fail;
    }

    // Check if it's dual-port controller. =====================================
    port_count = 2;
    res = init_port1_config();
    if (res != RESULT_OK) {
        msg("failed to configure second port(Error %x: %s)", res, strerror(res));
        port_count = 1;
    }

    // Test each port ==========================================================
    any_ok = false;
    for (int i = 0; i < port_count; i++) {
        res = port_self_test(i);
        if (res != RESULT_OK) {
            msg("port %d self test failed(Error %x: %s)", i, res, strerror(res));
            port_ok[i] = false;
            continue;
        }
        any_ok = true;
    }
    if (!any_ok) {
        res = RESULT_ERR_IO;
        goto fail;
    }

    // Enable interrupts =======================================================
    res = read_ctrl_config(&ctrl_config);
    if (res != RESULT_OK) {
        goto fail;
    }
    if (port_ok[0]) {
        ctrl_config |= CONFIG_FLAG_PORT0_INT;
    }
    if (port_ok[1]) {
        ctrl_config |= CONFIG_FLAG_PORT1_INT;
    }
    res = write_ctrl_config(ctrl_config);
    if (res != RESULT_OK) {
        goto fail;
    }

    // Register ports ==========================================================
    for (int i = 0; i < port_count; i++) {
        if (!port_ok[i]) {
            continue;
        }
        res = discovered_port(i);
        if (res != RESULT_OK) {
            printf("failed to register port %d(Error %lx: %s)", i, (long)res, strerror(res));
        }
    }
    return;
fail:
    printf("Error %lx: %s - aborting controller initialization", (long)res, strerror(res));
}

//==========================================================================*===

enum {
    PS2_CMD_IDENTIFY = 0xf2,
    PS2_CMD_ENABLE_SCANNING = 0xf4,
    PS2_CMD_DISABLE_SCANNING = 0xf5,
    PS2_CMD_RESET = 0xff
};

typedef enum PS2_DEVICE_TYPE {
    DEVICE_TYPE_KBD = 'K',
    DEVICE_TYPE_MOUSE = 'M'
} PS2_DEVICE_TYPE;

static RESULT wait_for_port_byte(uint8_t *received_byte_out, PS2_PORT *port, uint64_t timeout_ms) {
    uint64_t start_ms = syscall_get_uptime_ms();
    while (1) {
        if ((timeout_ms != 0) && (timeout_ms <= (syscall_get_uptime_ms() - start_ms))) {
            return RESULT_ERR_TIMEOUT;
        }
        if (ps2_port_is_byte_available(port)) {
            *received_byte_out = syscall_io_in8(DATA_PORT);
            return RESULT_OK;
        }
    }
}
static RESULT send_and_wait_ack(PS2_PORT *port, uint8_t cmd) {
    for (int retry_count = 0; retry_count < 3; retry_count++) {
        RESULT res = ps2_port_send_byte(port, cmd);
        if (res != RESULT_OK) {
            return res;
        }
        uint8_t byte;
        res = wait_for_port_byte(&byte, port, PS2_TIMEOUT_MS);
        if (res != RESULT_OK) {
            return res;
        }
        if (byte == PS2_RESP_RESEND) {
            if (retry_count == 2) {
                return RESULT_ERR_IO;
            }
            msg("command %#x - got RESEND. Trying again(Try %d/3)...", cmd, retry_count + 1);
            continue;
        } else if (byte != PS2_RESP_ACK) {
            printf("command %#x - expected ACK(0xfa), got %#x", cmd, byte);
            return RESULT_ERR_IO;
        }
        break;
    }
    return RESULT_OK;
}
static RESULT identify_device(PS2_DEVICE_TYPE *device_type_out, PS2_PORT *port) {
    RESULT res = send_and_wait_ack(port, PS2_CMD_DISABLE_SCANNING);
    PS2_DEVICE_TYPE type;
    long device_id_len = 0;
    if (res != RESULT_OK) {
        goto out;
    }
    res = send_and_wait_ack(port, PS2_CMD_IDENTIFY);
    if (res != RESULT_OK) {
        goto out;
    }
    uint8_t device_id_bytes[2];
    for (size_t i = 0; i < sizeof(device_id_bytes) / sizeof(*device_id_bytes); i++) {
        uint8_t byte;
        res = wait_for_port_byte(&byte, port, PS2_TIMEOUT_MS);
        if (res == RESULT_ERR_TIMEOUT) {
            break;
        } else if (res != RESULT_OK) {
            goto out;
        }
        device_id_bytes[i] = byte;
        device_id_len++;
    }
    type = DEVICE_TYPE_KBD;
    switch (device_id_len) {
    case 0:
        break;
    case 1:
        switch (device_id_bytes[0]) {
        case 0x00:
        case 0x03:
        case 0x04:
            type = DEVICE_TYPE_MOUSE;
            break;
        default:
            msg("Unknown device ID %#x - assuming it's keyboard", device_id_bytes[0]);
        }
        break;
    default:
        assert(device_id_len == 2);
        if (device_id_bytes[0] != 0xab) {
            msg("Unknown device ID %#x %#x - assuming it's keyboard", device_id_bytes[0], device_id_bytes[1]);
        }
        break;
    }
    *device_type_out = type;
    res = RESULT_OK;
out: {
    RESULT enable_scanning_result = send_and_wait_ack(port, PS2_CMD_ENABLE_SCANNING);
    if (enable_scanning_result != RESULT_OK) {
        msg("%s: scanning couldn't be enabled(Error %x: %s)", enable_scanning_result, strerror(enable_scanning_result));
    }
}
    return res;
}
static RESULT reset_device(PS2_PORT *port) {
    RESULT res;
    // Send reset command ======================================================
    bool reset_ack = false;
    bool reset_aa = false;
    bool bad_resp = false;
    res = ps2_port_send_byte(port, PS2_CMD_RESET);
    if (res != RESULT_OK) {
        goto fail_bad_ret;
    }
    // After successful reset, we should receive 0xfa, 0xaa response ===========
    for (size_t i = 0; i < 2; i++) {
        uint8_t byte;
        res = wait_for_port_byte(&byte, port, PS2_TIMEOUT_MS);
        if (res != RESULT_OK) {
            goto fail_bad_ret;
        }
        if (byte == PS2_RESP_ACK) {
            if (reset_ack) {
                bad_resp = true;
                break;
            }
            reset_ack = true;
        }
        if (byte == 0xaa) {
            if (reset_aa) {
                bad_resp = true;
                break;
            }
            reset_aa = true;
        }
    }
    if (!reset_ack || !reset_aa) {
        bad_resp = true;
    }
    if (bad_resp) {
        msg("Device did not respond to reset command properly");
        goto fail_io;
    }
    res = RESULT_OK;
fail_bad_ret:
    goto out;
fail_io:
    res = RESULT_ERR_IO;
out:
    return res;
}
static RESULT init_device(PS2_PORT *port) {
    PS2_DEVICE_TYPE type;
    // Send reset command ======================================================
    RESULT res = reset_device(port);
    if (res != RESULT_OK) {
        goto fail_bad_ret;
    }
    // Some devices also send its ID when it resets. We throw that away here.
    while (1) {
        uint8_t byte;
        res = wait_for_port_byte(&byte, port, PS2_TIMEOUT_MS);
        if (res == RESULT_ERR_TIMEOUT) {
            break;
        } else if (res != RESULT_OK) {
            return res;
        }
    }
    // Identify device =========================================================
    type = DEVICE_TYPE_KBD;
    {
        res = identify_device(&type, port);
        if (res == RESULT_ERR_IO) {
            type = DEVICE_TYPE_KBD;
            msg("Identification failed due to I/O error. Assuming it's keyboard.");
        } else if (res != RESULT_OK) {
            return res;
        }
    }
    switch (type) {
    case DEVICE_TYPE_KBD:
        res = kbd_register_kbd(port);
        if (res != RESULT_OK) {
            goto fail_bad_ret;
        }
        break;
    case DEVICE_TYPE_MOUSE:
        msg("Mouse is not supported yet");
        break;
    default:
        assert(false);
    }
    res = RESULT_OK;
    goto out;
fail_bad_ret:
    goto out;
out:
    return res;
}
void received_byte_from_port(PS2_PORT *port, uint8_t byte) {
    kbd_ps2_byte_received(port, byte);
}

//==========================================================================*===

static VECTOR(PS2_PORT) s_ports = {0};
static RESULT register_port(PS2_PORT *port) {
    return vector_push(&(s_ports), port);
}

void ps2_check_and_handle_irqs(void) {
    uint32_t irq_mask = (1U << IRQ_PORT0) | (1U << IRQ_PORT1);
    uint32_t pending_irqs = syscall_pic_poll_irq(irq_mask);
    if (pending_irqs == 0) {
        return;
    }

    while (1) {
        uint8_t status = syscall_io_in8(STATUS_PORT);
        if (!(status & STATUS_FLAG_OUTBUF_FULL)) {
            break;
        }
        uint8_t port_num = (status & STATUS_FLAG_PORT1_DATA) ? 1 : 0;
        uint8_t value = syscall_io_in8(DATA_PORT);
        for (long i = 0; i < s_ports.len; i++) {
            if (s_ports.data[i].port_num == port_num) {
                received_byte_from_port(&s_ports.data[i], value);
                break;
            }
        }
    }
}

void ps2_init(void) {
    init_ctrl();
    RESULT res = syscall_pic_unmask_irq(IRQ_PORT0);
    if (res != RESULT_OK) {
        msg("Failed to enable IRQ %d (Error %x: %s)", IRQ_PORT0, res, strerror(res));
        return;
    }
    res = syscall_pic_unmask_irq(IRQ_PORT1);
    if (res != RESULT_OK) {
        msg("Failed to enable IRQ %d (Error %x: %s)", IRQ_PORT1, res, strerror(res));
        return;
    }
    for (long i = 0; i < s_ports.len; i++) {
        PS2_PORT *port = &s_ports.data[i];
        res = init_device(port);
        if (res != RESULT_OK) {
            msg("Failed to initialize device %d (Error %x: %s)", i, res, strerror(res));
        }
    }
}

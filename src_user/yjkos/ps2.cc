/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

#include "ps2.hh"
#include <kernel/result.hh>
#include <new.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.hh>
#include <toolbox/base.hh>
#include <user/syscall.hh>
#include <vector.hh>

#define PS2_TIMEOUT 200

#define DATA_PORT 0x60
#define STATUS_PORT 0x64 /* Read only */
#define CMD_PORT 0x64    /* Write only */

/* PS/2 controller commands */
#define CMD_READ_CTRL_CONFIG 0x20
#define CMD_WRITE_CTRL_CONFIG 0x60
#define CMD_DISABLE_PORT1 0xa7
#define CMD_ENABLE_PORT1 0xa8
#define CMD_TEST_PORT1 0xa9
#define CMD_TEST_CTRL 0xaa
#define CMD_TEST_PORT0 0xab
#define CMD_DISABLE_PORT0 0xad
#define CMD_ENABLE_PORT0 0xae
#define CMD_WRITE_PORT1 0xd4

#define IRQ_PORT0 1
#define IRQ_PORT1 12

/* PS/2 controller configuration */
#define CONFIG_FLAG_PORT0_INT (1U << 0)
#define CONFIG_FLAG_PORT1_INT (1U << 1)
#define CONFIG_FLAG_SYS (1U << 2)
#define CONFIG_FLAG_PORT0_CLK_OFF (1U << 4)
#define CONFIG_FLAG_PORT1_CLK_OFF (1U << 5)
#define CONFIG_FLAG_PORT0_TRANS (1U << 6)

/* PS/2 controller status */
#define STATUS_FLAG_OUTBUF_FULL (1U << 0)
#define STATUS_FLAG_INBUF_FULL (1U << 1)
#define STATUS_FLAG_SYS (1U << 2)
#define STATUS_FLAG_CMD_DATA (1U << 3)
#define STATUS_TIMEOUT_ERR (1U << 6)
#define STATUS_PARITY_ERR (1U << 7)
#define STATUS_FLAG_PORT1_DATA (1U << 5)

struct PORT {
    /* Low-level operations ***************************************************/
    uint8_t port_idx;

    krnl::RESULT byte_received(uint8_t byte);
    bool is_byte_available(void);
    uint8_t receive_byte(void);
    krnl::RESULT send_byte(uint8_t byte);

    /* High-level operations **************************************************/
    krnl::RESULT register_port(void);
    /** Processes a byte received for this registered port. */
    void received_byte(uint8_t byte);
};

krnl::RESULT PORT::byte_received(uint8_t byte) {
    (void)byte;
    return krnl::RESULT_OK;
}

bool PORT::is_byte_available(void) {
    tb_assert(this->port_idx < 2);
    uint8_t status = u::syscall::io_in8(STATUS_PORT);
    if (!(status & STATUS_FLAG_OUTBUF_FULL)) {
        return false;
    }
    bool from_port1 = (status & STATUS_FLAG_PORT1_DATA) != 0;
    if (status & (STATUS_TIMEOUT_ERR | STATUS_PARITY_ERR)) {
        u::syscall::io_in8(DATA_PORT); /* Drain the bad byte. */
        return false;
    }
    if (from_port1 != (this->port_idx == 1)) {
        /* Leave the byte for the other port to receive. */
        return false;
    }
    return true;
}

uint8_t PORT::receive_byte(void) {
    return u::syscall::io_in8(DATA_PORT);
}

static krnl::RESULT wait_for_recv(void) {
    uint64_t oldtime = u::syscall::ticktime_load();
    bool timeout = true;
    while ((u::syscall::ticktime_load() - oldtime) < PS2_TIMEOUT) {
        uint8_t status = u::syscall::io_in8(STATUS_PORT);
        if (!(status & STATUS_FLAG_OUTBUF_FULL)) {
            continue;
        }
        if (status & (STATUS_TIMEOUT_ERR | STATUS_PARITY_ERR)) {
            u::syscall::io_in8(DATA_PORT); /* Drain the bad byte. */
            return krnl::RESULT_ERR_IO;
        }
        if (status & STATUS_FLAG_PORT1_DATA) {
            u::syscall::io_in8(DATA_PORT); /* Discard device data while awaiting a controller response. */
            continue;
        }
        timeout = false;
        break;
    }
    if (timeout) {
        tb_printf("ps2: receive wait timeout\n");
        return krnl::RESULT_ERR_IO;
    }
    return krnl::RESULT_OK;
}
static krnl::RESULT wait_for_send(void) {
    uint64_t oldtime = u::syscall::ticktime_load();
    bool timeout = true;
    while ((u::syscall::ticktime_load() - oldtime) < PS2_TIMEOUT) {
        uint8_t ctrl_status = u::syscall::io_in8(STATUS_PORT);
        if (!(ctrl_status & STATUS_FLAG_INBUF_FULL)) {
            timeout = false;
            break;
        }
    }
    if (timeout) {
        tb_printf("ps2: send wait timeout\n");
        return krnl::RESULT_ERR_IO;
    }
    return krnl::RESULT_OK;
}
static krnl::RESULT recv_from_ctrl(uint8_t *out) {
    krnl::RESULT res = wait_for_recv();
    if (res) {
        return res;
    }
    *out = u::syscall::io_in8(DATA_PORT);
    return krnl::RESULT_OK;
}
static krnl::RESULT send_to_ctrl(uint8_t cmd) {
    krnl::RESULT res = wait_for_send();
    if (res != krnl::RESULT_OK) {
        return res;
    }
    u::syscall::io_out8(CMD_PORT, cmd);
    return krnl::RESULT_OK;
}
static krnl::RESULT send_data_to_ctrl(uint8_t data) {
    krnl::RESULT res = wait_for_send();
    if (res != krnl::RESULT_OK) {
        return res;
    }
    u::syscall::io_out8(DATA_PORT, data);
    return krnl::RESULT_OK;
}
krnl::RESULT PORT::send_byte(uint8_t byte) {
    tb_assert(this->port_idx < 2);
    if (this->port_idx == 1) {
        krnl::RESULT res = send_to_ctrl(CMD_WRITE_PORT1);
        if (res != krnl::RESULT_OK) {
            return res;
        }
    }
    krnl::RESULT res = send_data_to_ctrl(byte);
    if (res != krnl::RESULT_OK) {
        return res;
    }
    return krnl::RESULT_OK;
}

static krnl::RESULT discovered_port(size_t port_index) {
    tb_assert(port_index < 2);
    krnl::RESULT res;
    PORT *port = new (NOTHROW) PORT;
    if (port == NULL) {
        res = krnl::RESULT_ERR_NOT_ENOUGH_MEMORY;
        goto out;
    }
    port->port_idx = port_index;
    uint8_t enable_cmd;
    if (port_index == 0) {
        enable_cmd = CMD_ENABLE_PORT0;
    } else {
        enable_cmd = CMD_ENABLE_PORT1;
    }
    res = send_to_ctrl(enable_cmd);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    res = port->register_port();
    delete port;
    if (res != krnl::RESULT_OK) {
        uint8_t disable_cmd;
        if (port_index == 0) {
            disable_cmd = CMD_DISABLE_PORT0;
        } else {
            disable_cmd = CMD_DISABLE_PORT1;
        }
        krnl::RESULT temp_res = send_to_ctrl(disable_cmd);
        if (temp_res != krnl::RESULT_OK) {
            tb_printf("%s: port couldn't be disabled(error %08x)\n", __PRETTY_FUNCTION__, res);
        }
        goto out;
    }
    /*
     * We can't undo register_port as of writing this code, so no further
     * errors are allowed.
     */
    res = krnl::RESULT_OK;
    goto out;
out:
    return res;
}

static krnl::RESULT disable_all(void) {
    krnl::RESULT res;

    res = send_to_ctrl(CMD_DISABLE_PORT0);
    if (res != krnl::RESULT_OK) {
        return res;
    }
    res = send_to_ctrl(CMD_DISABLE_PORT1);
    if (res != krnl::RESULT_OK) {
        return res;
    }
    return krnl::RESULT_OK;
}

static void empty_output_buffer(void) {
    while (u::syscall::io_in8(STATUS_PORT) & STATUS_FLAG_OUTBUF_FULL) {
        u::syscall::io_in8(DATA_PORT);
    }
}

static krnl::RESULT read_ctrl_config(uint8_t *out) {
    krnl::RESULT res;
    uint8_t ctrl_config = 0;
    res = send_to_ctrl(CMD_READ_CTRL_CONFIG);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    res = recv_from_ctrl(&ctrl_config);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
out:
    *out = ctrl_config;
    return res;
}

static krnl::RESULT write_ctrl_config(uint8_t ctrl_config) {
    krnl::RESULT res;
    res = send_to_ctrl(CMD_WRITE_CTRL_CONFIG);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    res = send_data_to_ctrl(ctrl_config);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
out:
    return res;
}

static krnl::RESULT init_port0_config(void) {
    krnl::RESULT res;
    uint8_t ctrl_config;
    res = read_ctrl_config(&ctrl_config);
    if (res != krnl::RESULT_OK) {
        return res;
    }
    ctrl_config &= ~(CONFIG_FLAG_PORT0_INT | CONFIG_FLAG_PORT0_TRANS | CONFIG_FLAG_PORT0_CLK_OFF);
    res = write_ctrl_config(ctrl_config);
    if (res != krnl::RESULT_OK) {
        return res;
    }
    return krnl::RESULT_OK;
}

static krnl::RESULT init_port1_config(void) {
    krnl::RESULT res;
    uint8_t ctrl_config;

    res = send_to_ctrl(CMD_ENABLE_PORT1);
    if (res != krnl::RESULT_OK) {
        return res;
    }
    res = read_ctrl_config(&ctrl_config);
    if (res != krnl::RESULT_OK) {
        return res;
    }
    if (ctrl_config & CONFIG_FLAG_PORT1_CLK_OFF) {
        return krnl::RESULT_ERR_IO;
    }

    res = send_to_ctrl(CMD_DISABLE_PORT1);
    if (res != krnl::RESULT_OK) {
        return res;
    }
    res = read_ctrl_config(&ctrl_config);
    if (res != krnl::RESULT_OK) {
        return res;
    }
    ctrl_config &= ~(CONFIG_FLAG_PORT1_INT | CONFIG_FLAG_PORT1_CLK_OFF);
    res = write_ctrl_config(ctrl_config);
    if (res != krnl::RESULT_OK) {
        return res;
    }
    return krnl::RESULT_OK;
}

static krnl::RESULT ctrl_self_test(void) {
    krnl::RESULT res;
    res = send_to_ctrl(CMD_TEST_CTRL);
    if (res != krnl::RESULT_OK) {
        return res;
    }
    uint8_t response;
    res = recv_from_ctrl(&response);
    if (res != krnl::RESULT_OK) {
        return res;
    }
    if (response != 0x55) {
        tb_printf("ps2: controller self test failed(response: %#x)\n", response);
        res = krnl::RESULT_ERR_IO;
        return res;
    }
    return krnl::RESULT_OK;
}

static krnl::RESULT port_self_test(int port) {
    uint8_t cmd = 0;
    uint8_t response;
    krnl::RESULT res;

    switch (port) {
    case 0:
        cmd = CMD_TEST_PORT0;
        break;
    case 1:
        cmd = CMD_TEST_PORT1;
        break;
    default:
        tb_assert(false);
    }
    res = send_to_ctrl(cmd);
    if (res != krnl::RESULT_OK) {
        return res;
    }
    res = recv_from_ctrl(&response);
    if (res != krnl::RESULT_OK) {
        return res;
    }
    if (response != 0x00) {
        tb_printf("ps2: port %d self test failed(response: %#x)\n", port, response);
        return krnl::RESULT_ERR_IO;
    }
    return krnl::RESULT_OK;
}

static void init_controller(void) {
    krnl::RESULT res;
    bool any_ok;
    bool port_ok[] = {true, true};
    int port_count;

    /* https://wiki.osdev.org/%228042%22_PS/2_Controller#Initialising_the_PS/2_Controller */

    /* Disable PS/2 devices ***************************************************/
    res = disable_all();
    if (res != krnl::RESULT_OK) {
        goto fail;
    }
    /* Empty the output buffer ************************************************/
    empty_output_buffer();

    /* Reconfigure controller (Only configure port 0) *************************/
    uint8_t ctrl_config;
    res = init_port0_config();
    if (res != krnl::RESULT_OK) {
        goto fail;
    }

    /* Run self-test **********************************************************/
    res = ctrl_self_test();
    if (res != krnl::RESULT_OK) {
        goto fail;
    }

    /* Self-test may have resetted the controller, so we reconfigure Port 0 again. */
    res = init_port0_config();
    if (res != krnl::RESULT_OK) {
        goto fail;
    }

    /* Check if it's dual-port controller. ************************************/
    port_count = 2;
    res = init_port1_config();
    if (res != krnl::RESULT_OK) {
        tb_printf("ps2: failed to configure second port(error %08x)\n", res);
        port_count = 1;
    }
    tb_printf("ps2: detected as %d-port controller\n", port_count);

    /* Test each port *********************************************************/
    any_ok = false;
    for (int i = 0; i < port_count; i++) {
        res = port_self_test(i);
        if (res != krnl::RESULT_OK) {
            tb_printf("ps2: port %d self test failed(error %08x)\n", i, res);
            port_ok[i] = false;
            continue;
        }
        any_ok = true;
    }
    if (!any_ok) {
        res = krnl::RESULT_ERR_IO;
        goto fail;
    }

    /* Enable interrupts ******************************************************/
    res = read_ctrl_config(&ctrl_config);
    if (res != krnl::RESULT_OK) {
        goto fail;
    }
    if (port_ok[0]) {
        ctrl_config |= CONFIG_FLAG_PORT0_INT;
    }
    if (port_ok[1]) {
        ctrl_config |= CONFIG_FLAG_PORT1_INT;
    }
    res = write_ctrl_config(ctrl_config);
    if (res != krnl::RESULT_OK) {
        goto fail;
    }

    /* Register ports *********************************************************/
    for (int i = 0; i < port_count; i++) {
        if (!port_ok[i]) {
            continue;
        }
        res = discovered_port(i);
        if (res != krnl::RESULT_OK) {
            tb_printf("ps2: failed to register port %d\n", i);
        }
    }
    return;
fail:
    tb_printf("ps2: error %08x occured. aborting controller initialization\n", res);
}

/******************************************************************************/

#define PS2_CMD_IDENTIFY 0xf2
#define PS2_CMD_ENABLE_SCANNING 0xf4
#define PS2_CMD_DISABLE_SCANNING 0xf5
#define PS2_CMD_RESET 0xff

#define PS2_RESPONSE_ACK 0xfa
#define PS2_RESPONSE_RESEND 0xfe

enum DEVICE_TYPE {
    DEVICE_TYPE_KEYBOARD = 'K',
    DEVICE_TYPE_MOUSE = 'M'
};

static krnl::RESULT wait_byte(uint8_t *out, PORT &port, uint64_t timeout) {
    uint64_t start_time = u::syscall::ticktime_load();
    while (1) {
        if ((timeout != 0) && (timeout <= (u::syscall::ticktime_load() - start_time))) {
            return krnl::RESULT_ERR_TIMEOUT;
        }
        if (port.is_byte_available()) {
            *out = port.receive_byte();
            return krnl::RESULT_OK;
        }
    }
}
static krnl::RESULT send_and_wait_ack(PORT &port, uint8_t cmd) {
    for (int try_cnt = 0; try_cnt < 3; try_cnt++) {
        krnl::RESULT res = port.send_byte(cmd);
        if (res != krnl::RESULT_OK) {
            return res;
        }
        uint8_t byte;
        res = wait_byte(&byte, port, PS2_TIMEOUT);
        if (res != krnl::RESULT_OK) {
            return res;
        }
        if (byte == PS2_RESPONSE_RESEND) {
            if (try_cnt == 2) {
                return krnl::RESULT_ERR_IO;
            }
            tb_printf("%s: command %#x - got RESEND. Trying again(Try %d/3)...\n", __PRETTY_FUNCTION__, cmd, try_cnt + 1);
            continue;
        } else if (byte != PS2_RESPONSE_ACK) {
            tb_printf("%s: command %#x - expected ACK(0xfa), got %#x\n", __PRETTY_FUNCTION__, cmd, byte);
            return krnl::RESULT_ERR_IO;
        }
        break;
    }
    return krnl::RESULT_OK;
}
static krnl::RESULT identify_device(DEVICE_TYPE *out, PORT &port) {
    krnl::RESULT res = send_and_wait_ack(port, PS2_CMD_DISABLE_SCANNING);
    DEVICE_TYPE type;
    long ident_len = 0;
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    res = send_and_wait_ack(port, PS2_CMD_IDENTIFY);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    uint8_t ident[2];
    for (size_t i = 0; i < sizeof(ident) / sizeof(*ident); i++) {
        uint8_t byte;
        res = wait_byte(&byte, port, PS2_TIMEOUT);
        if (res == krnl::RESULT_ERR_TIMEOUT) {
            break;
        } else if (res != krnl::RESULT_OK) {
            goto out;
        }
        ident[i] = byte;
        ident_len++;
    }
    type = DEVICE_TYPE_KEYBOARD;
    switch (ident_len) {
    case 0:
        break;
    case 1:
        switch (ident[0]) {
        case 0x00:
        case 0x03:
        case 0x04:
            type = DEVICE_TYPE_MOUSE;
            break;
        default:
            tb_printf("%s: unknown device ID %#x - assuming it's keyboard\n", __PRETTY_FUNCTION__, ident[0]);
        }
        break;
    default:
        tb_assert(ident_len == 2);
        if (ident[0] != 0xab) {
            tb_printf("%s: unknown device ID %#x %#x - assuming it's keyboard\n", __PRETTY_FUNCTION__, ident[0], ident[1]);
        }
        break;
    }
    *out = type;
    res = krnl::RESULT_OK;
out: {
    krnl::RESULT temp_res = send_and_wait_ack(port, PS2_CMD_ENABLE_SCANNING);
    if (temp_res != krnl::RESULT_OK) {
        tb_printf("%s: scanning couldn't be enabled(error %08x)\n", __PRETTY_FUNCTION__, res);
    }
}
    return res;
}
static krnl::RESULT reset_device(PORT &port) {
    krnl::RESULT res;
    /* Send reset command *****************************************************/
    bool reset_ack = false;
    bool reset_aa = false;
    bool bad_response = false;
    res = port.send_byte(PS2_CMD_RESET);
    if (res != krnl::RESULT_OK) {
        goto fail_bad_ret;
    }
    /* After successful reset, we should receive 0xfa, 0xaa response **********/
    for (size_t i = 0; i < 2; i++) {
        uint8_t byte;
        res = wait_byte(&byte, port, PS2_TIMEOUT);
        if (res != krnl::RESULT_OK) {
            goto fail_bad_ret;
        }
        if (byte == PS2_RESPONSE_ACK) {
            if (reset_ack) {
                bad_response = true;
                break;
            }
            reset_ack = true;
        }
        if (byte == 0xaa) {
            if (reset_aa) {
                bad_response = true;
                break;
            }
            reset_aa = true;
        }
    }
    if (!reset_ack || !reset_aa) {
        bad_response = true;
    }
    if (bad_response) {
        tb_printf("%s: device did not respond to reset command properly\n", __PRETTY_FUNCTION__);
        goto fail_io;
    }
    res = krnl::RESULT_OK;
fail_bad_ret:
    goto out;
fail_io:
    res = krnl::RESULT_ERR_IO;
out:
    return res;
}
static krnl::RESULT init_device(PORT &port) {
    DEVICE_TYPE type;
    /* Send reset command *****************************************************/
    krnl::RESULT res = reset_device(port);
    if (res != krnl::RESULT_OK) {
        goto fail_bad_ret;
    }
    /* Some devices also send its ID when it resets. We throw that away here. */
    while (1) {
        uint8_t byte;
        res = wait_byte(&byte, port, PS2_TIMEOUT);
        if (res == krnl::RESULT_ERR_TIMEOUT) {
            break;
        } else if (res != krnl::RESULT_OK) {
            return res;
        }
    }
    /* Identify device ********************************************************/
    type = DEVICE_TYPE_KEYBOARD;
    {
        res = identify_device(&type, port);
        if (res == krnl::RESULT_ERR_IO) {
            type = DEVICE_TYPE_KEYBOARD;
            tb_printf("%s: identification failed due to I/O error. assuming it's keyboard.\n", __PRETTY_FUNCTION__);
        } else if (res != krnl::RESULT_OK) {
            return res;
        }
    }
    switch (type) {
    case DEVICE_TYPE_KEYBOARD:
        tb_printf("%s: keyboard is not supported yet\n", __PRETTY_FUNCTION__);
        // res = ps2kbd_init(port);
        // if (res != krnl::RESULT_OK) {
        // goto fail_bad_ret;
        // }
        break;
    case DEVICE_TYPE_MOUSE:
        tb_printf("%s: mouse is not supported yet\n", __PRETTY_FUNCTION__);
        break;
    default:
        tb_assert(false);
    }
    res = krnl::RESULT_OK;
    goto out;
fail_bad_ret:
    goto out;
out:
    return res;
}
void PORT::received_byte(uint8_t byte) {
    krnl::RESULT res = this->byte_received(byte);
    if (res != krnl::RESULT_OK) {
        tb_printf("%s: error occured while processing received data from the device (error %08x)\n", __PRETTY_FUNCTION__, res);
    }
}

/******************************************************************************/

static tb::VECTOR<PORT> s_ports;

krnl::RESULT PORT::register_port(void) {
    return s_ports.push(this);
}

void u::ps2::check_and_handle_irqs(void) {
    uint32_t irq_mask = (1U << IRQ_PORT0) | (1U << IRQ_PORT1);
    uint32_t pending_irqs = u::syscall::pic_poll_irq(irq_mask);
    if (pending_irqs == 0) {
        return;
    }

    while (1) {
        uint8_t status = u::syscall::io_in8(STATUS_PORT);
        if (!(status & STATUS_FLAG_OUTBUF_FULL)) {
            break;
        }
        uint8_t port_idx = (status & STATUS_FLAG_PORT1_DATA) ? 1 : 0;
        uint8_t value = u::syscall::io_in8(DATA_PORT);
        for (long i = 0; i < s_ports.len(); i++) {
            if (s_ports[i].port_idx == port_idx) {
                s_ports[i].received_byte(value);
                break;
            }
        }
    }
}

void u::ps2::init(void) {
    init_controller();
    for (long i = 0; i < s_ports.len(); i++) {
        PORT &port = s_ports[i];
        krnl::RESULT res = init_device(port);
        if (res != krnl::RESULT_OK) {
            tb_printf("%s: failed to initialize (error %08x)\n", __PRETTY_FUNCTION__, res);
        }
    }
}

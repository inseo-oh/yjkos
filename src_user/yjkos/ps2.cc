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

static const int ps2_timeout = 200;

static const int data_port = 0x60;
static const int status_port = 0x64 /* Read only */;
static const int cmd_port = 0x64    /* Write only */;

/* PS/2 controller commands */
static const int cmd_read_ctrl_config = 0x20;
static const int cmd_write_ctrl_config = 0x60;
static const int cmd_disable_port1 = 0xa7;
static const int cmd_enable_port1 = 0xa8;
static const int cmd_test_port1 = 0xa9;
static const int cmd_test_ctrl = 0xaa;
static const int cmd_test_port0 = 0xab;
static const int cmd_disable_port0 = 0xad;
static const int cmd_enable_port0 = 0xae;
static const int cmd_write_port1 = 0xd4;

static const int irq_port0 = 1;
static const int irq_port1 = 12;

/* PS/2 controller configuration */
static const unsigned int config_flag_port0_int = (1U << 0);
static const unsigned int config_flag_port1_int = (1U << 1);
static const unsigned int config_flag_sys = (1U << 2);
static const unsigned int config_flag_port0_clk_off = (1U << 4);
static const unsigned int config_flag_port1_clk_off = (1U << 5);
static const unsigned int config_flag_port0_trans = (1U << 6);

/* PS/2 controller status */
static const unsigned int status_flag_outbuf_full = (1U << 0);
static const unsigned int status_flag_inbuf_full = (1U << 1);
static const unsigned int status_flag_sys = (1U << 2);
static const unsigned int status_flag_cmd_data = (1U << 3);
static const unsigned int status_timeout_err = (1U << 6);
static const unsigned int status_parity_err = (1U << 7);
static const unsigned int status_flag_port1_data = (1U << 5);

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
    uint8_t status = u::syscall::io_in8(status_port);
    if (!(status & status_flag_outbuf_full)) {
        return false;
    }
    bool from_port1 = (status & status_flag_port1_data) != 0;
    if (status & (status_timeout_err | status_parity_err)) {
        u::syscall::io_in8(data_port); /* Drain the bad byte. */
        return false;
    }
    if (from_port1 != (this->port_idx == 1)) {
        /* Leave the byte for the other port to receive. */
        return false;
    }
    return true;
}

uint8_t PORT::receive_byte(void) {
    return u::syscall::io_in8(data_port);
}

static krnl::RESULT wait_for_recv(void) {
    uint64_t oldtime = u::syscall::ticktime_load();
    bool timeout = true;
    while ((u::syscall::ticktime_load() - oldtime) < ps2_timeout) {
        uint8_t status = u::syscall::io_in8(status_port);
        if (!(status & status_flag_outbuf_full)) {
            continue;
        }
        if (status & (status_timeout_err | status_parity_err)) {
            u::syscall::io_in8(data_port); /* Drain the bad byte. */
            return krnl::RESULT_ERR_IO;
        }
        if (status & status_flag_port1_data) {
            u::syscall::io_in8(data_port); /* Discard device data while awaiting a controller response. */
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
    while ((u::syscall::ticktime_load() - oldtime) < ps2_timeout) {
        uint8_t ctrl_status = u::syscall::io_in8(status_port);
        if (!(ctrl_status & status_flag_inbuf_full)) {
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
    *out = u::syscall::io_in8(data_port);
    return krnl::RESULT_OK;
}
static krnl::RESULT send_to_ctrl(uint8_t cmd) {
    krnl::RESULT res = wait_for_send();
    if (res != krnl::RESULT_OK) {
        return res;
    }
    u::syscall::io_out8(cmd_port, cmd);
    return krnl::RESULT_OK;
}
static krnl::RESULT send_data_to_ctrl(uint8_t data) {
    krnl::RESULT res = wait_for_send();
    if (res != krnl::RESULT_OK) {
        return res;
    }
    u::syscall::io_out8(data_port, data);
    return krnl::RESULT_OK;
}
krnl::RESULT PORT::send_byte(uint8_t byte) {
    tb_assert(this->port_idx < 2);
    if (this->port_idx == 1) {
        krnl::RESULT res = send_to_ctrl(cmd_write_port1);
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
        enable_cmd = cmd_enable_port0;
    } else {
        enable_cmd = cmd_enable_port1;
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
            disable_cmd = cmd_disable_port0;
        } else {
            disable_cmd = cmd_disable_port1;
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

    res = send_to_ctrl(cmd_disable_port0);
    if (res != krnl::RESULT_OK) {
        return res;
    }
    res = send_to_ctrl(cmd_disable_port1);
    if (res != krnl::RESULT_OK) {
        return res;
    }
    return krnl::RESULT_OK;
}

static void empty_output_buffer(void) {
    while (u::syscall::io_in8(status_port) & status_flag_outbuf_full) {
        u::syscall::io_in8(data_port);
    }
}

static krnl::RESULT read_ctrl_config(uint8_t *out) {
    krnl::RESULT res;
    uint8_t ctrl_config = 0;
    res = send_to_ctrl(cmd_read_ctrl_config);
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
    res = send_to_ctrl(cmd_write_ctrl_config);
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
    ctrl_config &= ~(config_flag_port0_int | config_flag_port0_trans | config_flag_port0_clk_off);
    res = write_ctrl_config(ctrl_config);
    if (res != krnl::RESULT_OK) {
        return res;
    }
    return krnl::RESULT_OK;
}

static krnl::RESULT init_port1_config(void) {
    krnl::RESULT res;
    uint8_t ctrl_config;

    res = send_to_ctrl(cmd_enable_port1);
    if (res != krnl::RESULT_OK) {
        return res;
    }
    res = read_ctrl_config(&ctrl_config);
    if (res != krnl::RESULT_OK) {
        return res;
    }
    if (ctrl_config & config_flag_port1_clk_off) {
        return krnl::RESULT_ERR_IO;
    }

    res = send_to_ctrl(cmd_disable_port1);
    if (res != krnl::RESULT_OK) {
        return res;
    }
    res = read_ctrl_config(&ctrl_config);
    if (res != krnl::RESULT_OK) {
        return res;
    }
    ctrl_config &= ~(config_flag_port1_int | config_flag_port1_clk_off);
    res = write_ctrl_config(ctrl_config);
    if (res != krnl::RESULT_OK) {
        return res;
    }
    return krnl::RESULT_OK;
}

static krnl::RESULT ctrl_self_test(void) {
    krnl::RESULT res;
    res = send_to_ctrl(cmd_test_ctrl);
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
        cmd = cmd_test_port0;
        break;
    case 1:
        cmd = cmd_test_port1;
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
        ctrl_config |= config_flag_port0_int;
    }
    if (port_ok[1]) {
        ctrl_config |= config_flag_port1_int;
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

static const int ps2_cmd_identify = 0xf2;
static const int ps2_cmd_enable_scanning = 0xf4;
static const int ps2_cmd_disable_scanning = 0xf5;
static const int ps2_cmd_reset = 0xff;

static const int ps2_response_ack = 0xfa;
static const int ps2_response_resend = 0xfe;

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
        res = wait_byte(&byte, port, ps2_timeout);
        if (res != krnl::RESULT_OK) {
            return res;
        }
        if (byte == ps2_response_resend) {
            if (try_cnt == 2) {
                return krnl::RESULT_ERR_IO;
            }
            tb_printf("%s: command %#x - got RESEND. Trying again(Try %d/3)...\n", __PRETTY_FUNCTION__, cmd, try_cnt + 1);
            continue;
        } else if (byte != ps2_response_ack) {
            tb_printf("%s: command %#x - expected ACK(0xfa), got %#x\n", __PRETTY_FUNCTION__, cmd, byte);
            return krnl::RESULT_ERR_IO;
        }
        break;
    }
    return krnl::RESULT_OK;
}
static krnl::RESULT identify_device(DEVICE_TYPE *out, PORT &port) {
    krnl::RESULT res = send_and_wait_ack(port, ps2_cmd_disable_scanning);
    DEVICE_TYPE type;
    long ident_len = 0;
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    res = send_and_wait_ack(port, ps2_cmd_identify);
    if (res != krnl::RESULT_OK) {
        goto out;
    }
    uint8_t ident[2];
    for (size_t i = 0; i < sizeof(ident) / sizeof(*ident); i++) {
        uint8_t byte;
        res = wait_byte(&byte, port, ps2_timeout);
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
    krnl::RESULT temp_res = send_and_wait_ack(port, ps2_cmd_enable_scanning);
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
    res = port.send_byte(ps2_cmd_reset);
    if (res != krnl::RESULT_OK) {
        goto fail_bad_ret;
    }
    /* After successful reset, we should receive 0xfa, 0xaa response **********/
    for (size_t i = 0; i < 2; i++) {
        uint8_t byte;
        res = wait_byte(&byte, port, ps2_timeout);
        if (res != krnl::RESULT_OK) {
            goto fail_bad_ret;
        }
        if (byte == ps2_response_ack) {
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
        res = wait_byte(&byte, port, ps2_timeout);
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
    uint32_t irq_mask = (1U << irq_port0) | (1U << irq_port1);
    uint32_t pending_irqs = u::syscall::pic_poll_irq(irq_mask);
    if (pending_irqs == 0) {
        return;
    }

    while (1) {
        uint8_t status = u::syscall::io_in8(status_port);
        if (!(status & status_flag_outbuf_full)) {
            break;
        }
        uint8_t port_idx = (status & status_flag_port1_data) ? 1 : 0;
        uint8_t value = u::syscall::io_in8(data_port);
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

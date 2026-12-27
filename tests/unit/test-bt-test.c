/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef BT_TEST_STANDALONE
#include "qemu/osdep.h"
#endif
#include "chardev/bt-test.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Independent wire expectations; no vendor/controller/host engine is linked. */
static unsigned long checks;
#define CHECK(c) do { \
    checks++; \
    if (!(c)) { \
        fprintf(stderr, "failed at %s:%d: %s\n", __FILE__, __LINE__, #c); \
        exit(1); \
    } \
} while (0)

static uint16_t rd16(const uint8_t *p)
{
    return p[0] | ((uint16_t)p[1] << 8);
}

static void wr16(uint8_t *p, unsigned value)
{
    p[0] = value;
    p[1] = value >> 8;
}

static void send_command(BtTest *s, unsigned op, const uint8_t *data, unsigned n)
{
    uint8_t wire[259] = { 1, op, op >> 8, n };

    CHECK(n <= 255);
    if (n) {
        memcpy(wire + 4, data, n);
    }
    bt_test_feed(s, wire, n + 4);
}

static unsigned read_packet(BtTest *s, uint8_t wire[259])
{
    unsigned header, length;

    if (!bt_test_read(s, wire, 1)) {
        return 0;
    }
    CHECK(wire[0] == 4 || wire[0] == 2);
    header = wire[0] == 4 ? 3 : 5;
    for (unsigned i = 1; i < header; i++) {
        CHECK(bt_test_read(s, wire + i, 1) == 1);
    }
    length = header + (wire[0] == 4 ? wire[2] : rd16(wire + 3));
    CHECK(length <= 259);
    for (unsigned i = header; i < length; i++) {
        CHECK(bt_test_read(s, wire + i, 1) == 1);
    }
    return length;
}

static unsigned expect_event(BtTest *s, uint8_t code, uint8_t wire[259])
{
    unsigned n = read_packet(s, wire);

    CHECK(n >= 3 && wire[0] == 4 && wire[1] == code);
    return n;
}

static void expect_complete(BtTest *s, unsigned op, unsigned status)
{
    uint8_t wire[259];

    CHECK(expect_event(s, 0x0e, wire) >= 7);
    CHECK(rd16(wire + 4) == op && wire[6] == status);
}

static void expect_status(BtTest *s, unsigned op, unsigned status)
{
    uint8_t wire[259];

    CHECK(expect_event(s, 0x0f, wire) == 7);
    CHECK(wire[3] == status && wire[4] == 1 && rd16(wire + 5) == op);
}

static void quiet(BtTest *s)
{
    uint8_t wire[259];
    CHECK(read_packet(s, wire) == 0);
    CHECK(!s->fault);
}

static void simple_command(BtTest *s, unsigned op, const uint8_t *p, unsigned n)
{
    send_command(s, op, p, n);
    expect_complete(s, op, 0);
}

static void reset_init(BtTest *s, BtTestScenario scenario)
{
    const uint8_t mask[8] = { 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff };
    const uint8_t one = 1;

    bt_test_init(s);
    CHECK(bt_test_set_scenario(s, scenario));
    simple_command(s, 0x0c03, NULL, 0);
    simple_command(s, 0x0c01, mask, sizeof(mask));
    simple_command(s, 0x0c56, &one, 1);
}

static void connect_link(BtTest *s)
{
    const uint8_t create[13] = { 1, 0, 0, 0, 0, 2, 0x18, 0xcc, 1, 0, 0, 0, 1 };
    uint8_t wire[259];

    send_command(s, 0x0405, create, sizeof(create));
    expect_status(s, 0x0405, 0);
    CHECK(expect_event(s, 3, wire) == 14);
    CHECK(wire[3] == (s->scenario == BT_TEST_REJECT_CONNECTION ? 4 : 0));
    CHECK(rd16(wire + 4) == 1 && wire[12] == 1);
}

static void authenticate(BtTest *s)
{
    const uint8_t handle[] = { 1, 0 };
    const uint8_t io[] = { 1, 0, 0, 0, 0, 2, 1, 0, 3 };
    uint8_t wire[259];

    send_command(s, 0x0411, handle, sizeof(handle));
    expect_status(s, 0x0411, 0);
    CHECK(expect_event(s, 0x31, wire) == 9);
    CHECK(!memcmp(wire + 3, io, 6));
    simple_command(s, 0x042b, io, sizeof(io));
    CHECK(expect_event(s, s->scenario == BT_TEST_PASSKEY ? 0x3b : 0x33, wire) == 13);
    CHECK(wire[9] == 0x40 && wire[10] == 0xe2 && wire[11] == 1 && wire[12] == 0);
    if (s->scenario != BT_TEST_PASSKEY) {
        simple_command(s, 0x042c, io, 6);
    }
    CHECK(expect_event(s, 0x36, wire) == 10);
    CHECK(wire[3] == (s->scenario == BT_TEST_REJECT_AUTH ? 5 : 0));
    if (s->scenario != BT_TEST_REJECT_AUTH) {
        CHECK(expect_event(s, 0x18, wire) == 26);
        for (unsigned i = 9; i < 25; i++) {
            CHECK(wire[i] == 0); /* Explicit public fixture, no crypto. */
        }
        CHECK(wire[25] == (s->scenario == BT_TEST_UNAUTHENTICATED ? 4 : 5));
    }
    CHECK(expect_event(s, 6, wire) == 6);
    CHECK(wire[3] == (s->scenario == BT_TEST_REJECT_AUTH ? 5 : 0));
}

static void encrypt_link(BtTest *s)
{
    const uint8_t handle[] = { 1, 0, 1 };
    uint8_t wire[259];

    send_command(s, 0x0413, handle, sizeof(handle));
    expect_status(s, 0x0413, 0);
    CHECK(expect_event(s, 8, wire) == 7);
    CHECK(wire[3] == (s->scenario == BT_TEST_REJECT_ENCRYPTION ? 5 : 0));
    CHECK(wire[6] == (s->scenario == BT_TEST_REJECT_ENCRYPTION ? 0 : 1));
    if (s->encrypted) {
        send_command(s, 0x1408, handle, 2);
        CHECK(expect_event(s, 0x0e, wire) == 10);
        CHECK(rd16(wire + 4) == 0x1408 && wire[6] == 0 && rd16(wire + 7) == 1);
        CHECK(wire[9] == (s->scenario == BT_TEST_SHORT_KEY ? 7 : 16));
    }
}

static void setup_link(BtTest *s, BtTestScenario scenario)
{
    reset_init(s, scenario);
    connect_link(s);
    authenticate(s);
    encrypt_link(s);
    quiet(s);
}

static void send_acl_fragment(BtTest *s, unsigned boundary,
                              const uint8_t *p, unsigned n)
{
    uint8_t wire[133] = { 2, 1, boundary << 4, n, n >> 8 };

    CHECK(n <= 128);
    memcpy(wire + 5, p, n);
    bt_test_feed(s, wire, n + 5);
}

static void completed(BtTest *s)
{
    uint8_t wire[259];
    const uint8_t expected[] = { 4, 0x13, 5, 1, 1, 0, 1, 0 };

    CHECK(expect_event(s, 0x13, wire) == sizeof(expected));
    CHECK(!memcmp(wire, expected, sizeof(expected)));
}

static void send_l2cap(BtTest *s, unsigned cid, const uint8_t *p, unsigned n)
{
    uint8_t data[676];
    unsigned at = 0;

    CHECK(n <= 672);
    wr16(data, n);
    wr16(data + 2, cid);
    memcpy(data + 4, p, n);
    do {
        unsigned chunk = n + 4 - at;
        if (chunk > 128) {
            chunk = 128;
        }
        send_acl_fragment(s, at ? 1 : 2, data + at, chunk);
        completed(s);
        at += chunk;
    } while (at < n + 4);
}

static unsigned expect_acl(BtTest *s, unsigned cid, uint8_t wire[259])
{
    unsigned n = read_packet(s, wire);

    CHECK(n >= 9 && wire[0] == 2 && rd16(wire + 1) == 0x2001);
    CHECK(rd16(wire + 3) == n - 5 && rd16(wire + 5) == n - 9);
    CHECK(rd16(wire + 7) == cid);
    return n;
}

static unsigned connect_channel(BtTest *s, unsigned index, unsigned result)
{
    uint8_t request[] = { 2, 0x22, 4, 0, index ? 0x13 : 0x11, 0, 0x80 + index, 0 };
    uint8_t wire[259];

    send_l2cap(s, 1, request, sizeof(request));
    CHECK(expect_acl(s, 1, wire) == 21);
    CHECK(wire[9] == 3 && wire[10] == 0x22 && rd16(wire + 17) == result);
    CHECK(rd16(wire + 13) == (result ? 0 : 0x40 + index));
    CHECK(rd16(wire + 15) == 0x80 + index);
    if (result) {
        return 0;
    }
    CHECK(expect_acl(s, 1, wire) == 21 && wire[9] == 4);
    CHECK(rd16(wire + 13) == 0x80 + index && rd16(wire + 19) == 128);
    return wire[10];
}

static void configure_channel(BtTest *s, unsigned index, unsigned id)
{
    uint8_t request[] = { 4, 0x23, 8, 0, 0x40 + index, 0, 0, 0, 1, 2, 128, 0 };
    uint8_t response[] = { 5, id, 6, 0, 0x40 + index, 0, 0, 0, 0, 0 };
    uint8_t wire[259];

    send_l2cap(s, 1, request, sizeof(request));
    CHECK(expect_acl(s, 1, wire) == 19 && wire[9] == 5);
    CHECK(rd16(wire + 13) == 0x80 + index && rd16(wire + 17) == 0);
    send_l2cap(s, 1, response, sizeof(response));
    CHECK(s->channel[index].configured_in && s->channel[index].configured_out);
    quiet(s);
}

static void open_channel(BtTest *s, unsigned index)
{
    unsigned id = connect_channel(s, index, 0);
    configure_channel(s, index, id);
}

static void select_boot(BtTest *s, unsigned expected)
{
    const uint8_t boot = 0x70;
    uint8_t wire[259];

    send_l2cap(s, 0x40, &boot, 1);
    CHECK(expect_acl(s, 0x80, wire) == 10 && wire[9] == expected);
    CHECK(s->boot == (expected == 0));
}

static void setup_keyboard(BtTest *s)
{
    setup_link(s, BT_TEST_CONFIRM);
    open_channel(s, 0);
    select_boot(s, 0);
    open_channel(s, 1);
}

static void test_init_and_framing(void)
{
    BtTest s;
    uint8_t wire[259], command[259];
    const uint8_t buffer_expected[] = { 4, 0x0e, 11, 1, 5, 0x10, 0, 128, 0, 0, 1, 0, 0, 0 };
    const uint8_t supported[64] = {
        [0] = 0x31, [1] = 0xae, [2] = 1, [5] = 0xc0, [7] = 0x80,
        [10] = 0xe0, [12] = 0x80, [14] = 0x80, [17] = 0x40,
        [18] = 0x80, [19] = 0x8b, [20] = 0x10,
    };

    bt_test_init(&s);
    send_command(&s, 0x1005, NULL, 0);
    CHECK(read_packet(&s, wire) == sizeof(buffer_expected));
    CHECK(!memcmp(wire, buffer_expected, sizeof(buffer_expected)));
    send_command(&s, 0x1002, NULL, 0);
    CHECK(read_packet(&s, wire) == 71);
    CHECK(!memcmp(wire + 7, supported, sizeof(supported)));
    quiet(&s);
    /* Maximum command, arbitrary segmentation and embedded H4-like payload. */
    memset(command, 0x03, sizeof(command));
    command[0] = 1;
    command[1] = command[2] = 0xff;
    command[3] = 255;
    command[20] = 1;
    command[21] = 3;
    command[22] = 0x0c;
    command[23] = 0;
    for (unsigned chunk = 1; chunk <= 259; chunk++) {
        bt_test_init(&s);
        for (unsigned at = 0; at < sizeof(command); at += chunk) {
            unsigned n = sizeof(command) - at;
            bt_test_feed(&s, command + at, n < chunk ? n : chunk);
        }
        expect_complete(&s, 0xffff, 1);
        CHECK(s.resets == 0 && s.commands == 1 && s.input_used == 0);
        quiet(&s);
    }
}

static void test_discovery(void)
{
    BtTest s;
    uint8_t wire[259];
    const uint8_t inquiry[] = { 0x33, 0x8b, 0x9e, 4, 0 };

    reset_init(&s, BT_TEST_CONFIRM);
    for (uint8_t mode = 0; mode < 3; mode++) {
        simple_command(&s, 0x0c45, &mode, 1);
        send_command(&s, 0x0401, inquiry, sizeof(inquiry));
        expect_status(&s, 0x0401, 0);
        CHECK(expect_event(&s, mode == 2 ? 0x2f : mode == 1 ? 0x22 : 2, wire) ==
              (mode == 2 ? 258u : 18u));
        CHECK(wire[3] == 1 && wire[4] == 1 && wire[9] == 2);
        CHECK(wire[mode ? 12 : 13] == 0x40 && wire[mode ? 13 : 14] == 5);
        if (mode == 2) {
            CHECK(wire[19] == 9 && !memcmp(wire + 20, "QEMU Synthetic", 14));
        }
        CHECK(expect_event(&s, 1, wire) == 4 && wire[3] == 0);
        quiet(&s);
    }
}

static void test_boot_order_and_keys(void)
{
    BtTest s;
    uint8_t wire[259], first[9];
    const uint8_t boot = 0x70, usages[6] = { 4, 5, 0, 0, 0, 0 }, release[6] = { 0 };
    const uint8_t press_expected[] = { 0xa1, 1, 0x22, 0, 4, 5, 0, 0, 0, 0 };
    const uint8_t release_expected[] = { 0xa1, 1, 0, 0, 0, 0, 0, 0, 0, 0 };

    setup_link(&s, BT_TEST_CONFIRM);
    CHECK(!bt_test_keys(&s, 0, usages));
    connect_channel(&s, 1, 4); /* No control/Boot yet. */
    open_channel(&s, 0);
    send_l2cap(&s, 0x40, &boot, 1);
    CHECK(!s.boot);
    CHECK(bt_test_read(&s, first, sizeof(first)) == 9);
    CHECK(!s.boot); /* Even a partially delivered positive handshake is insufficient. */
    CHECK(bt_test_read(&s, wire, 1) == 1 && wire[0] == 0 && s.boot);
    CHECK(!bt_test_keys(&s, 0, usages));
    open_channel(&s, 1);
    CHECK(bt_test_keys(&s, 0x22, usages));
    CHECK(expect_acl(&s, 0x81, wire) == 19);
    CHECK(!memcmp(wire + 9, press_expected, sizeof(press_expected)));
    CHECK(bt_test_keys(&s, 0, release));
    CHECK(expect_acl(&s, 0x81, wire) == 19);
    CHECK(!memcmp(wire + 9, release_expected, sizeof(release_expected)));
    CHECK(s.reports == 2);
    quiet(&s);
}

static void test_early_interrupt_and_protocol_rejection(void)
{
    BtTest s;
    uint8_t wire[259];
    const uint8_t boot = 0x70;
    const uint8_t interrupt[] = { 2, 0x24, 4, 0, 0x13, 0, 0x81, 0 };

    setup_link(&s, BT_TEST_CONFIRM);
    open_channel(&s, 0);
    send_l2cap(&s, 0x40, &boot, 1);
    CHECK(!s.boot);
    send_l2cap(&s, 1, interrupt, sizeof(interrupt));
    CHECK(expect_acl(&s, 0x80, wire) == 10 && wire[9] == 0);
    CHECK(expect_acl(&s, 1, wire) == 21 && rd16(wire + 17) == 4);
    CHECK(!s.channel[1].peer);
    setup_link(&s, BT_TEST_REJECT_BOOT);
    open_channel(&s, 0);
    select_boot(&s, 3);
    connect_channel(&s, 1, 4);
    setup_link(&s, BT_TEST_BUSY_BOOT);
    open_channel(&s, 0);
    select_boot(&s, 1);
    select_boot(&s, 0);
    quiet(&s);
}

static void test_association_negatives(void)
{
    BtTest s;
    const uint8_t keys[6] = { 4 };

    reset_init(&s, BT_TEST_REJECT_CONNECTION);
    connect_link(&s);
    CHECK(!s.linked && !s.authenticated);
    quiet(&s);
    reset_init(&s, BT_TEST_REJECT_AUTH);
    connect_link(&s);
    authenticate(&s);
    CHECK(!s.authenticated && !s.encrypted);
    connect_channel(&s, 0, 3);
    CHECK(!bt_test_keys(&s, 0, keys));
    reset_init(&s, BT_TEST_UNAUTHENTICATED);
    connect_link(&s);
    authenticate(&s);
    CHECK(!s.authenticated);
    connect_channel(&s, 0, 3);
    setup_link(&s, BT_TEST_REJECT_ENCRYPTION);
    CHECK(s.authenticated && !s.encrypted);
    connect_channel(&s, 0, 3);
    setup_link(&s, BT_TEST_SHORT_KEY);
    CHECK(s.authenticated && s.encrypted); /* Host must reject key-size fixture7. */
    setup_link(&s, BT_TEST_PASSKEY);
    CHECK(s.authenticated && s.encrypted);
    quiet(&s);
}

static void test_signaling_mtu(void)
{
    BtTest s;
    uint8_t signal[68] = { 0 }, wire[259];

    setup_link(&s, BT_TEST_CONFIRM);
    signal[0] = 9; /* A recognized response preceding the first request. */
    signal[1] = 0x51;
    signal[2] = 56;
    signal[60] = 8;
    signal[61] = 0x52;
    signal[62] = 4;
    send_l2cap(&s, 1, signal, sizeof(signal));
    CHECK(expect_acl(&s, 1, wire) == 17);
    CHECK(wire[9] == 1 && wire[10] == 0x52 && rd16(wire + 13) == 1 && rd16(wire + 15) == 64);
    quiet(&s);
    signal[60] = 9; /* Responses only: discard the entire oversized C-frame. */
    send_l2cap(&s, 1, signal, sizeof(signal));
    quiet(&s);
    memset(signal, 0, sizeof(signal));
    signal[0] = 8;
    signal[1] = 0x53;
    signal[2] = 60;
    send_l2cap(&s, 1, signal, 64);
    CHECK(expect_acl(&s, 1, wire) == 73 && wire[9] == 9);
    signal[2] = 61;
    send_l2cap(&s, 1, signal, 65);
    CHECK(expect_acl(&s, 1, wire) == 17 && rd16(wire + 15) == 64);
    quiet(&s);
}

static void test_signaling_rejection_and_fragmentation(void)
{
    BtTest s;
    uint8_t signal[200] = { 8, 0x31, 60, 0 }, wire[259];
    const uint8_t unknown[] = { 0x0c, 0x44, 0, 0 };
    const uint8_t invalid[] = { 6, 0x45, 4, 0, 0x66, 0, 0x77, 0 };

    setup_link(&s, BT_TEST_CONFIRM);
    send_l2cap(&s, 1, unknown, sizeof(unknown));
    CHECK(expect_acl(&s, 1, wire) == 15 && wire[9] == 1 && rd16(wire + 13) == 0);
    send_l2cap(&s, 1, invalid, sizeof(invalid));
    CHECK(expect_acl(&s, 1, wire) == 19 && rd16(wire + 13) == 2);
    CHECK(rd16(wire + 15) == 0x66 && rd16(wire + 17) == 0x77);
    /* Two valid Echo requests in one C-frame produce two responses. */
    signal[0] = 8;
    signal[1] = 0x46;
    signal[2] = 4;
    signal[8] = 8;
    signal[9] = 0x47;
    send_l2cap(&s, 1, signal, 12);
    /* H4 ACL5 + L2CAP4 + signaling4 + echoed data4 = 17 bytes. */
    CHECK(expect_acl(&s, 1, wire) == 17 && wire[9] == 9 && wire[10] == 0x46);
    CHECK(!memcmp(wire + 13, signal + 4, 4));
    CHECK(expect_acl(&s, 1, wire) == 13 && wire[9] == 9 && wire[10] == 0x47);
    /* Oversized C-frame reassembled from multiple credited HCI ACL fragments. */
    memset(signal, 0, sizeof(signal));
    signal[0] = 8;
    signal[1] = 0x48;
    wr16(signal + 2, sizeof(signal) - 4);
    send_l2cap(&s, 1, signal, sizeof(signal));
    CHECK(expect_acl(&s, 1, wire) == 17 && wire[10] == 0x48);
    quiet(&s);
}

static void test_configuration(void)
{
    BtTest s;
    uint8_t wire[259];
    uint8_t config[] = { 4, 0x61, 8, 0, 0x40, 0, 0, 0, 1, 2, 47, 0 };
    unsigned id;

    setup_link(&s, BT_TEST_CONFIRM);
    id = connect_channel(&s, 0, 0);
    send_l2cap(&s, 1, config, sizeof(config));
    CHECK(expect_acl(&s, 1, wire) == 23 && rd16(wire + 17) == 1);
    CHECK(wire[19] == 1 && wire[20] == 2 && rd16(wire + 21) == 48);
    CHECK(!s.channel[0].configured_out);
    config[8] = 0x7e;
    send_l2cap(&s, 1, config, sizeof(config));
    CHECK(expect_acl(&s, 1, wire) == 23 && rd16(wire + 17) == 3);
    config[8] = 0xfe; /* Hint may be ignored; default receive MTU is672. */
    send_l2cap(&s, 1, config, sizeof(config));
    CHECK(expect_acl(&s, 1, wire) == 19 && rd16(wire + 17) == 0);
    CHECK(s.channel[0].peer_mtu == 672);
    configure_channel(&s, 0, id);
}

static void test_credits_and_host_fragmentation(void)
{
    BtTest s;
    uint8_t wire[259], joined[80];
    const uint8_t buffer[] = { 3, 0, 0, 1, 0, 0, 0 }, one = 1;
    const uint8_t done[] = { 1, 1, 0, 1, 0 };
    const uint8_t inquiry[] = { 0x33, 0x8b, 0x9e, 4, 0 };
    unsigned used = 0;

    reset_init(&s, BT_TEST_CONFIRM);
    simple_command(&s, 0x0c33, buffer, sizeof(buffer));
    simple_command(&s, 0x0c31, &one, 1);
    connect_link(&s);
    authenticate(&s);
    encrypt_link(&s);
    {
        const uint8_t zero_handles = 0;
        send_command(&s, 0x0c35, &zero_handles, 1);
        CHECK(s.command_ready && s.host_pending == 0);
        quiet(&s); /* Core7.3.40 explicitly permits Num_Handles=0. */
    }
    {
        const uint8_t echo[] = { 8, 0x62, 0, 0 };
        send_l2cap(&s, 1, echo, sizeof(echo));
    }
    /* HCI ACL payload limit3 forces L2CAP fragmentation; one host credit. */
    for (unsigned fragment = 0; fragment < 3; fragment++) {
        unsigned n = read_packet(&s, wire);
        CHECK(n == (fragment == 2 ? 7u : 8u));
        CHECK(rd16(wire + 1) == (fragment ? 0x1001 : 0x2001));
        memcpy(joined + used, wire + 5, n - 5);
        used += n - 5;
        CHECK(s.host_pending == 1);
        quiet(&s);
        send_command(&s, 0x0c35, done, sizeof(done));
        CHECK(s.command_ready); /* No ordinary credit consumed. */
    }
    CHECK(used == 8 && rd16(joined) == 4 && rd16(joined + 2) == 1);
    CHECK(joined[4] == 9 && joined[5] == 0x62);
    quiet(&s); /* No success Command Complete for Host Completed Packets. */
    send_command(&s, 0x0401, inquiry, sizeof(inquiry));
    CHECK(!s.command_ready);
    send_command(&s, 0x0c35, done, sizeof(done)); /* Invalid over-credit. */
    CHECK(!s.command_ready && s.host_pending == 0);
    expect_status(&s, 0x0401, 0);
    expect_event(&s, 2, wire);
    expect_event(&s, 1, wire);
    CHECK(expect_event(&s, 0x0e, wire) == 7 && rd16(wire + 4) == 0x0c35 && wire[6] == 0x12);
    quiet(&s);
}

static void test_queue_and_usage_bounds(void)
{
    BtTest s;
    uint8_t wire[259], keys[6] = { 4 };

    setup_keyboard(&s);
    keys[1] = 4;
    CHECK(!bt_test_keys(&s, 0, keys));
    keys[1] = 1;
    CHECK(!bt_test_keys(&s, 0, keys));
    keys[1] = 224;
    CHECK(!bt_test_keys(&s, 0, keys));
    keys[1] = 0;
    for (unsigned i = 0; i < 16; i++) {
        CHECK(bt_test_keys(&s, i, keys));
    }
    CHECK(!bt_test_keys(&s, 0, keys) && s.reports == 16 && !s.fault);
    for (unsigned i = 0; i < 16; i++) {
        CHECK(expect_acl(&s, 0x81, wire) == 19 && wire[11] == i);
    }
    quiet(&s);
}

static void test_reset_fault_and_isolation(void)
{
    BtTest s, other;
    uint8_t wire[259], key[6] = { 4 }, first;
    const uint8_t oversized[] = { 2, 1, 0x20, 0xff, 0xff };

    setup_keyboard(&s);
    bt_test_init(&other);
    CHECK(bt_test_keys(&s, 0, key));
    CHECK(bt_test_read(&s, &first, 1) == 1 && first == 2);
    send_command(&s, 0x0c03, NULL, 0);
    /* Reset keeps H4 framing: finish old packet before Reset Complete. */
    CHECK(bt_test_read(&s, wire, 18) == 18);
    expect_complete(&s, 0x0c03, 0);
    CHECK(!s.linked && !s.boot && !s.host_pending && s.reports == 1);
    bt_test_feed(&s, oversized, sizeof(oversized));
    CHECK(s.fault);
    CHECK(expect_event(&s, 0x10, wire) == 4);
    send_command(&s, 0x0c03, NULL, 0);
    CHECK(read_packet(&s, wire) == 0 && s.fault);
    bt_test_reset(&s);
    CHECK(!s.fault && s.command_ready && s.input_used == 0);
    CHECK(!other.fault && other.resets == 0 && other.commands == 0);
    simple_command(&s, 0x0c03, NULL, 0);
    quiet(&s);
}

static void test_disconnect_and_mask(void)
{
    BtTest s;
    uint8_t wire[259];
    const uint8_t disconnect[] = { 1, 0, 0x13 }, mask[8] = { 0 };
    const uint8_t invalid_done[] = { 1, 0xff, 0xff, 1, 0 };
    const uint8_t inquiry[] = { 0x33, 0x8b, 0x9e, 4, 0 };

    setup_keyboard(&s);
    send_command(&s, 0x0406, disconnect, sizeof(disconnect));
    expect_status(&s, 0x0406, 0);
    CHECK(expect_event(&s, 5, wire) == 7 && wire[6] == 0x13);
    CHECK(!s.linked && !s.boot && !s.channel[0].peer && !s.channel[1].peer);
    CHECK(!bt_test_disconnect(&s));
    simple_command(&s, 0x0c01, mask, sizeof(mask));
    send_command(&s, 0x0401, inquiry, sizeof(inquiry));
    expect_status(&s, 0x0401, 0);
    quiet(&s); /* Inquiry events masked, command event unmaskable. */
    send_command(&s, 0x0c35, invalid_done, sizeof(invalid_done));
    quiet(&s); /* Disabled flow control must ignore Host Completed Packets. */
}

static void test_host_done_without_connection(void)
{
    BtTest s;
    uint8_t wire[259];
    const uint8_t buffer[] = { 128, 0, 0, 2, 0, 0, 0 }, one = 1;
    const uint8_t done[] = { 1, 1, 0, 1, 0 };
    unsigned no_connection_reply;

    reset_init(&s, BT_TEST_CONFIRM);
    simple_command(&s, 0x0c33, buffer, sizeof(buffer));
    simple_command(&s, 0x0c31, &one, 1);
    send_command(&s, 0x0c35, done, sizeof(done));
    no_connection_reply = read_packet(&s, wire);
    /* Core Vol4 E7.3.40: ignore if no connection or local loopback exists. */
    CHECK(no_connection_reply == 0);
    CHECK(s.command_ready && s.host_pending == 0);
}

static void test_host_buffer_ignored_synchronous_length(void)
{
    BtTest s;
    uint8_t wire[259];
    const uint8_t buffer[] = { 128, 0, 0x55, 2, 0, 0, 0 };
    unsigned host_buffer_status;

    reset_init(&s, BT_TEST_CONFIRM);
    send_command(&s, 0x0c33, buffer, sizeof(buffer));
    CHECK(expect_event(&s, 0x0e, wire) == 7 && rd16(wire + 4) == 0x0c33);
    host_buffer_status = wire[6];
    /* Core Vol4 E7.3.39: synchronous total0 makes its length irrelevant. */
    CHECK(host_buffer_status == 0);
    CHECK(s.host_buffer_set && s.host_mtu == 128 && s.host_buffers == 2);
    quiet(&s);
}

static void test_get_report_current_state(void)
{
    BtTest s;
    uint8_t wire[259];
    const uint8_t keys[6] = { 4, 5 }, release[6] = { 0 };
    const uint8_t get_report[] = { 0x41, 1 };
    const uint8_t expected[] = { 0xa1, 1, 0x22, 0, 4, 5, 0, 0, 0, 0 };
    const uint8_t released[] = { 0xa1, 1, 0, 0, 0, 0, 0, 0, 0, 0 };

    setup_keyboard(&s);
    CHECK(bt_test_keys(&s, 0x22, keys));
    CHECK(expect_acl(&s, 0x81, wire) == 19);
    CHECK(!memcmp(wire + 9, expected, sizeof(expected)));
    send_l2cap(&s, 0x40, get_report, sizeof(get_report));
    CHECK(expect_acl(&s, 0x80, wire) == 19);
    /* HID1.1.2 3.1.2.3: synchronous read must reflect the current report. */
    CHECK(memcmp(wire + 9, expected, sizeof(expected)) == 0);
    CHECK(bt_test_keys(&s, 0, release));
    CHECK(expect_acl(&s, 0x81, wire) == 19);
    send_l2cap(&s, 0x40, get_report, sizeof(get_report));
    CHECK(expect_acl(&s, 0x80, wire) == 19);
    CHECK(!memcmp(wire + 9, released, sizeof(released)));
    /* Pending interrupt reports remain queued even if their state is stale. */
    CHECK(bt_test_keys(&s, 0x22, keys));
    CHECK(bt_test_keys(&s, 0, release));
    send_l2cap(&s, 0x40, get_report, sizeof(get_report));
    CHECK(expect_acl(&s, 0x81, wire) == 19);
    CHECK(!memcmp(wire + 9, expected, sizeof(expected)));
    CHECK(expect_acl(&s, 0x81, wire) == 19);
    CHECK(!memcmp(wire + 9, released, sizeof(released)));
    CHECK(expect_acl(&s, 0x80, wire) == 19);
    CHECK(!memcmp(wire + 9, released, sizeof(released)));
    quiet(&s);
}

static void test_partial_ack_disconnect_reconnect(void)
{
    BtTest s;
    uint8_t wire[259], prefix[9];
    const uint8_t boot = 0x70, keys[6] = { 4 };

    setup_link(&s, BT_TEST_CONFIRM);
    open_channel(&s, 0);
    send_l2cap(&s, 0x40, &boot, 1);
    CHECK(bt_test_read(&s, prefix, sizeof(prefix)) == 9 && !s.boot);
    CHECK(bt_test_disconnect(&s));
    CHECK(bt_test_read(&s, wire, 1) == 1 && wire[0] == 0 && !s.boot);
    CHECK(expect_event(&s, 5, wire) == 7);
    CHECK(!s.linked && !s.boot && !s.channel[0].peer && !s.channel[1].peer);
    quiet(&s);
    connect_link(&s);
    authenticate(&s);
    encrypt_link(&s);
    CHECK(!s.boot && !bt_test_keys(&s, 0, keys));
    open_channel(&s, 0);
    connect_channel(&s, 1, 4);
    select_boot(&s, 0);
    open_channel(&s, 1);
    CHECK(bt_test_keys(&s, 0, keys));
    CHECK(expect_acl(&s, 0x81, wire) == 19);
    quiet(&s);
}

static void test_unsupported_hid_control(void)
{
    BtTest s;
    uint8_t wire[259];
    const uint8_t unsupported = 0x10; /* Deprecated NOP is outside the subset. */
    unsigned unsupported_control_reply;

    setup_keyboard(&s);
    send_l2cap(&s, 0x40, &unsupported, 1);
    unsupported_control_reply = read_packet(&s, wire);
    CHECK(unsupported_control_reply == 0);
    CHECK(s.linked && s.encrypted && s.boot && s.channel[0].peer && s.channel[1].peer);
    CHECK(bt_test_disconnect(&s));
    CHECK(expect_event(&s, 5, wire) == 7);
    quiet(&s);
}

static void test_unsupported_virtual_cable_control(void)
{
    BtTest s;
    uint8_t wire[259];
    const uint8_t unsupported = 0x15;
    unsigned virtual_cable_reply;

    setup_keyboard(&s);
    send_l2cap(&s, 0x40, &unsupported, 1);
    virtual_cable_reply = read_packet(&s, wire);
    /* No virtual-cable/bond support; do not masquerade as its teardown. */
    CHECK(virtual_cable_reply == 0);
    CHECK(s.linked && s.encrypted && s.boot && s.channel[0].peer && s.channel[1].peer);
    CHECK(bt_test_disconnect(&s));
    CHECK(expect_event(&s, 5, wire) == 7);
    quiet(&s);
}

int main(int argc, char **argv)
{
    static const struct {
        const char *name;
        void (*run)(void);
    } tests[] = {
        { "framing", test_init_and_framing },
        { "discovery", test_discovery },
        { "boot-keys", test_boot_order_and_keys },
        { "boot-rejection", test_early_interrupt_and_protocol_rejection },
        { "association", test_association_negatives },
        { "signaling-mtu", test_signaling_mtu },
        { "signaling-fragments", test_signaling_rejection_and_fragmentation },
        { "configuration", test_configuration },
        { "credits", test_credits_and_host_fragmentation },
        { "queue-bounds", test_queue_and_usage_bounds },
        { "reset", test_reset_fault_and_isolation },
        { "disconnect-mask", test_disconnect_and_mask },
        { "host-done-disconnected", test_host_done_without_connection },
        { "host-buffer-ignored-sco", test_host_buffer_ignored_synchronous_length },
        { "get-report-held", test_get_report_current_state },
        { "boot-disconnect-pending", test_partial_ack_disconnect_reconnect },
        { "hid-control-unsupported", test_unsupported_hid_control },
        { "hid-control-virtual-cable", test_unsupported_virtual_cable_control },
    };
    unsigned first = 0, last = sizeof(tests) / sizeof(tests[0]);

    for (int arg = 1; arg < argc; arg++) {
        if (!strcmp(argv[arg], "--baseline")) {
            last = 12;
        } else if (!strncmp(argv[arg], "--case=", 7)) {
            bool found = false;
            for (unsigned i = 0; i < sizeof(tests) / sizeof(tests[0]); i++) {
                if (!strcmp(argv[arg] + 7, tests[i].name)) {
                    first = i;
                    last = i + 1;
                    found = true;
                    break;
                }
            }
            if (!found) {
                return 2;
            }
        }
    }
    printf("1..%u\n", last - first);
    for (unsigned i = first; i < last; i++) {
        tests[i].run();
        printf("ok %u - %s\n", i - first + 1, tests[i].name);
    }
    printf("# checks=%lu context=%zu synthetic-only\n", checks, sizeof(BtTest));
    return 0;
}

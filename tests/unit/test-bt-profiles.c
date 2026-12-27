/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef BT_TEST_STANDALONE
#include "qemu/osdep.h"
#endif
#include "chardev/bt-test.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Wire oracles are independent of the profile implementation and registry. */
static unsigned long checks;
#define CHECK(c) do { \
    checks++; \
    if (!(c)) { \
        fprintf(stderr, "failed at %s:%d: %s\n", __FILE__, __LINE__, #c); \
        exit(1); \
    } \
} while (0)

static unsigned rd16(const uint8_t *p)
{
    return p[0] | ((unsigned)p[1] << 8);
}

static void wr16(uint8_t *p, unsigned value)
{
    p[0] = value;
    p[1] = value >> 8;
}

static unsigned packet(BtTest *s, uint8_t p[259])
{
    unsigned header, length;
    if (!bt_test_read(s, p, 1)) {
        return 0;
    }
    CHECK(p[0] == 2 || p[0] == 4);
    header = p[0] == 2 ? 5 : 3;
    for (unsigned i = 1; i < header; i++) {
        CHECK(bt_test_read(s, p + i, 1) == 1);
    }
    length = header + (p[0] == 2 ? rd16(p + 3) : p[2]);
    CHECK(length <= 259);
    for (unsigned i = header; i < length; i++) {
        CHECK(bt_test_read(s, p + i, 1) == 1);
    }
    return length;
}

static void quiet(BtTest *s)
{
    uint8_t p[259];
    CHECK(packet(s, p) == 0 && !s->fault);
}

static void command(BtTest *s, unsigned op, const uint8_t *p, unsigned n)
{
    uint8_t wire[259] = { 1, op, op >> 8, n };
    CHECK(n <= 255);
    if (n) {
        memcpy(wire + 4, p, n);
    }
    for (unsigned i = 0; i < n + 4; i++) {
        bt_test_feed(s, wire + i, 1);
    }
}

static void cc(BtTest *s, unsigned op, unsigned status)
{
    uint8_t p[259];
    CHECK(packet(s, p) >= 7 && p[0] == 4 && p[1] == 0x0e);
    CHECK(p[3] == 1 && rd16(p + 4) == op && p[6] == status);
}

static void cs(BtTest *s, unsigned op, unsigned status)
{
    uint8_t p[259];
    CHECK(packet(s, p) == 7 && p[0] == 4 && p[1] == 0x0f);
    CHECK(p[3] == status && p[4] == 1 && rd16(p + 5) == op);
}

static void simple(BtTest *s, unsigned op, const uint8_t *p, unsigned n)
{
    command(s, op, p, n);
    cc(s, op, 0);
}

static void init(BtTest *s, BtTestProfile profile)
{
    const uint8_t mask[8] = { 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff };
    bt_test_init(s);
    CHECK(bt_test_set_profile(s, profile));
    simple(s, 0x0c03, NULL, 0);
    simple(s, 0x0c01, mask, 8);
}

static void le_create(BtTest *s, bool success)
{
    uint8_t p[25] = { 0x10, 0, 0x10, 0, 0, 0,
                       3, 0, 0, 0, 0, 2, 0,
                       0x18, 0, 0x28, 0, 0, 0, 0xc8, 0, 0, 0, 0, 0 };
    uint8_t wire[259];
    p[6] = s->profile == BT_TEST_BLE_DATA ? 4 : 3;
    command(s, 0x200d, p, 25);
    cs(s, 0x200d, 0);
    CHECK(packet(s, wire) == 22 && wire[1] == 0x3e && wire[2] == 19);
    CHECK(wire[3] == 1 && wire[4] == (success ? 0 : 0x3e));
    CHECK(rd16(wire + 5) == 1 && wire[7] == 0 && wire[8] == 0);
    CHECK(!memcmp(wire + 9, p + 6, 6));
    CHECK(rd16(wire + 15) == 0x18 && rd16(wire + 17) == 0);
    CHECK(rd16(wire + 19) == 0xc8 && wire[21] == 0);
    CHECK(s->linked == success && !s->authenticated && !s->encrypted);
}

static void acl(BtTest *s, unsigned boundary, const uint8_t *p, unsigned n)
{
    const uint8_t expected[] = { 4, 0x13, 5, 1, 1, 0, 1, 0 };
    uint8_t wire[133] = { 2, 1, boundary << 4, n, n >> 8 }, out[259];
    CHECK(n <= 128);
    memcpy(wire + 5, p, n);
    bt_test_feed(s, wire, n + 5);
    CHECK(packet(s, out) == sizeof(expected));
    CHECK(!memcmp(out, expected, sizeof(expected)));
}

static void sdu(BtTest *s, unsigned cid, const uint8_t *p, unsigned n)
{
    uint8_t wire[128];
    CHECK(n <= 124);
    wr16(wire, n);
    wr16(wire + 2, cid);
    memcpy(wire + 4, p, n);
    acl(s, s->profile >= BT_TEST_BLE_SENSOR ? 0 : 2, wire, n + 4);
}

static unsigned read_sdu(BtTest *s, unsigned cid, uint8_t *out)
{
    uint8_t p[259];
    unsigned n = packet(s, p);
    CHECK(n >= 9 && n <= 133 && p[0] == 2 && rd16(p + 1) == 0x2001);
    CHECK(rd16(p + 3) == n - 5 && rd16(p + 5) == n - 9);
    CHECK(rd16(p + 7) == cid);
    memcpy(out, p + 9, n - 9);
    return n - 9;
}

static void expect_sdu(BtTest *s, unsigned cid, const uint8_t *p, unsigned n)
{
    uint8_t out[128];
    CHECK(read_sdu(s, cid, out) == n);
    CHECK(!memcmp(out, p, n));
}

static void att(BtTest *s, const uint8_t *request, unsigned n,
                const uint8_t *response, unsigned m)
{
    sdu(s, 4, request, n);
    expect_sdu(s, 4, response, m);
}

static void read_value(BtTest *s, unsigned handle, const uint8_t *value, unsigned n)
{
    uint8_t request[] = { 0x0a, handle, handle >> 8 };
    uint8_t response[23] = { 0x0b };
    memcpy(response + 1, value, n);
    att(s, request, 3, response, n + 1);
}

static void subscribe(BtTest *s, bool enable)
{
    const uint8_t request[] = { 0x12, 12, 0, enable, 0 };
    const uint8_t response = 0x13;
    att(s, request, 5, &response, 1);
}

static void test_registry(void)
{
    BtTest s, other;
    uint8_t partial = 1, empty[6] = { 0 };
    bt_test_init(&s);
    bt_test_init(&other);
    CHECK(s.profile == BT_TEST_KEYBOARD);
    CHECK(!bt_test_profile_info(BT_TEST_PROFILES));
    CHECK(!bt_test_set_profile(&s, BT_TEST_PROFILES));
    for (unsigned i = 0; i < BT_TEST_PROFILES; i++) {
        const BtTestProfileInfo *p = bt_test_profile_info(i);
        CHECK(p && p->name && p->device_name && strstr(p->capabilities, "synthetic"));
        CHECK(bt_test_set_profile(&s, i));
        CHECK(s.profile == i && other.profile == BT_TEST_KEYBOARD);
        CHECK(!bt_test_keys(&s, 0, empty) && !bt_test_mouse(&s, 0, 0, 0));
        bt_test_feed(&s, &partial, 1);
        CHECK(!bt_test_set_profile(&s, (i + 1) % BT_TEST_PROFILES));
        bt_test_reset(&s);
        CHECK(s.profile == i && !s.input_used && s.command_ready);
    }
    /* The public LE scenario boundary belongs to that fixture, independent
     * of which new profile is last in the registry. */
    CHECK(bt_test_set_profile(&s, BT_TEST_BLE_DATA));
    CHECK(!bt_test_set_scenario(&s, BT_TEST_REJECT_AUTH));
    CHECK(bt_test_set_scenario(&s, BT_TEST_REJECT_CONNECTION));
    CHECK(bt_test_set_profile(&s, BT_TEST_MOUSE));
    CHECK(s.scenario == BT_TEST_CONFIRM);
    CHECK(!bt_test_data(&s, empty, 6) && !bt_test_sensor(&s, 100, 2000));
}

static void open_mouse_channel(BtTest *s, unsigned index)
{
    uint8_t connection[] = { 2, 0x22, 4, 0, index ? 0x13 : 0x11, 0,
                             0x80 + index, 0 };
    uint8_t config[] = { 4, 0x23, 8, 0, 0x40 + index, 0, 0, 0, 1, 2, 128, 0 };
    uint8_t response[] = { 5, 0, 6, 0, 0x40 + index, 0, 0, 0, 0, 0 };
    uint8_t out[128];
    sdu(s, 1, connection, sizeof(connection));
    CHECK(read_sdu(s, 1, out) == 12 && out[0] == 3 && out[1] == 0x22);
    CHECK(rd16(out + 4) == 0x40 + index && rd16(out + 8) == 0);
    CHECK(read_sdu(s, 1, out) == 12 && out[0] == 4);
    response[1] = out[1];
    sdu(s, 1, config, sizeof(config));
    CHECK(read_sdu(s, 1, out) == 10 && out[0] == 5 && rd16(out + 8) == 0);
    sdu(s, 1, response, sizeof(response));
    quiet(s);
}

static void setup_mouse(BtTest *s)
{
    const uint8_t one = 1, handle[] = { 1, 0, 1 };
    const uint8_t create[13] = { 2, 0, 0, 0, 0, 2, 0x18, 0xcc, 1, 0, 0, 0, 1 };
    const uint8_t io[] = { 2, 0, 0, 0, 0, 2, 1, 0, 3 };
    const uint8_t boot = 0x70, ack = 0;
    uint8_t wire[259];
    init(s, BT_TEST_MOUSE);
    simple(s, 0x0c56, &one, 1);
    command(s, 0x0405, create, 13);
    cs(s, 0x0405, 0);
    CHECK(packet(s, wire) == 14 && wire[1] == 3 && wire[3] == 0);
    command(s, 0x0411, handle, 2);
    cs(s, 0x0411, 0);
    CHECK(packet(s, wire) == 9 && wire[1] == 0x31);
    simple(s, 0x042b, io, 9);
    CHECK(packet(s, wire) == 13 && wire[1] == 0x33);
    simple(s, 0x042c, io, 6);
    CHECK(packet(s, wire) == 10 && wire[1] == 0x36 && wire[3] == 0);
    CHECK(packet(s, wire) == 26 && wire[1] == 0x18 && wire[25] == 5);
    CHECK(packet(s, wire) == 6 && wire[1] == 6 && wire[3] == 0);
    command(s, 0x0413, handle, 3);
    cs(s, 0x0413, 0);
    CHECK(packet(s, wire) == 7 && wire[1] == 8 && wire[6] == 1);
    open_mouse_channel(s, 0);
    CHECK(!bt_test_mouse(s, 1, 10, -10));
    sdu(s, 0x40, &boot, 1);
    CHECK(!bt_test_mouse(s, 1, 10, -10));
    expect_sdu(s, 0x80, &ack, 1);
    open_mouse_channel(s, 1);
}

static void test_mouse(void)
{
    BtTest s;
    uint8_t out[259];
    const uint8_t inquiry[] = { 0x33, 0x8b, 0x9e, 4, 0 };
    const uint8_t get[] = { 0x41, 2 }, held[] = { 0xa1, 2, 5, 0, 0 };
    const uint8_t moving[] = { 0xa1, 2, 5, 0x81, 0x7f };
    const uint8_t released[] = { 0xa1, 2, 0, 0, 0 };
    const uint8_t keyboard[6] = { 4 };
    init(&s, BT_TEST_MOUSE);
    command(&s, 0x0401, inquiry, 5);
    cs(&s, 0x0401, 0);
    CHECK(packet(&s, out) == 18 && out[1] == 2);
    CHECK(out[4] == 2 && out[9] == 2 && out[13] == 0x80 && out[14] == 5);
    CHECK(packet(&s, out) == 4 && out[1] == 1);
    setup_mouse(&s);
    CHECK(!bt_test_keys(&s, 0, keyboard));
    CHECK(!bt_test_mouse(&s, 8, 0, 0));
    CHECK(!bt_test_mouse(&s, 0, -128, 0));
    CHECK(!bt_test_mouse(&s, 0, 0, 128));
    CHECK(bt_test_mouse(&s, 5, -127, 127));
    expect_sdu(&s, 0x81, moving, 5);
    sdu(&s, 0x40, get, 2);
    expect_sdu(&s, 0x80, held, 5);
    CHECK(bt_test_mouse(&s, 0, 0, 0));
    expect_sdu(&s, 0x81, released, 5);
    for (unsigned i = 0; i < 16; i++) {
        CHECK(bt_test_mouse(&s, i & 7, i, -(int)i));
    }
    CHECK(!bt_test_mouse(&s, 0, 0, 0) && s.mouse_buttons == 7);
    for (unsigned i = 0; i < 16; i++) {
        CHECK(read_sdu(&s, 0x81, out) == 5);
        CHECK(out[0] == 0xa1 && out[1] == 2 && out[2] == (i & 7));
        CHECK(out[3] == i && out[4] == (uint8_t)-(int)i);
    }
    CHECK(bt_test_disconnect(&s) && s.mouse_buttons == 0);
    CHECK(packet(&s, out) == 7 && out[1] == 5);
    quiet(&s);
}

static void test_le_capabilities(void)
{
    BtTest s;
    uint8_t out[259];
    const uint8_t supported[64] = {
        [0] = 0x20, [5] = 0xc0, [10] = 0xe0, [14] = 0xa8,
        [15] = 2, [25] = 7, [26] = 0x1c, [27] = 0x20,
    };
    const uint8_t buffer[] = { 4, 0x0e, 7, 1, 2, 0x20, 0, 128, 0, 1 };
    const uint8_t features[8] = { 0 };
    init(&s, BT_TEST_BLE_SENSOR);
    command(&s, 0x1002, NULL, 0);
    CHECK(packet(&s, out) == 71 && out[1] == 0x0e && out[6] == 0);
    CHECK(!memcmp(out + 7, supported, 64));
    command(&s, 0x2002, NULL, 0);
    CHECK(packet(&s, out) == sizeof(buffer) && !memcmp(out, buffer, sizeof(buffer)));
    command(&s, 0x2003, NULL, 0);
    CHECK(packet(&s, out) == 15 && !memcmp(out + 7, features, 8));
    command(&s, 0x1003, NULL, 0);
    CHECK(packet(&s, out) == 15 && out[11] == 0x60);
    command(&s, 0x1001, NULL, 0);
    CHECK(packet(&s, out) == 15 && out[7] == 6 && out[10] == 6);
    command(&s, 0x1009, NULL, 0);
    CHECK(packet(&s, out) == 13 && out[7] == 0xf0 && out[12] == 2);
    command(&s, 0x2002, features, 1);
    cc(&s, 0x2002, 0x12);
    /* Never route Classic or LE security requests into fake-auth success. */
    for (unsigned op = 0x0411; op <= 0x0413; op += 2) {
        command(&s, op, NULL, 0);
        cc(&s, op, 1);
    }
    command(&s, 0x2019, features, 8);
    cc(&s, 0x2019, 1);
    quiet(&s);
}

static void test_le_scan(void)
{
    BtTest s;
    uint8_t out[259], params[] = { 0, 0x10, 0, 8, 0, 0, 0 };
    const uint8_t enable[] = { 1, 1 }, disable[] = { 0, 1 }, zero[8] = { 0 };
    const uint8_t expected[] = { 2, 1, 0, 0, 3, 0, 0, 0, 0, 2, 22,
        2, 1, 6, 5, 3, 0x0f, 0x18, 0x1a, 0x18,
        12, 9, 'Q', 'E', 'M', 'U', ' ', 'S', 'e', 'n', 's', 'o', 'r', 0xe2 };
    init(&s, BT_TEST_BLE_SENSOR);
    simple(&s, 0x200c, enable, 2); /* Official reset scan defaults are usable. */
    CHECK(packet(&s, out) == sizeof(expected) + 3 && out[1] == 0x3e);
    CHECK(!memcmp(out + 3, expected, sizeof(expected)));
    simple(&s, 0x200c, disable, 2);
    params[3] = 0x11;
    command(&s, 0x200b, params, 7);
    cc(&s, 0x200b, 0x12);
    params[3] = 8;
    simple(&s, 0x200b, params, 7);
    simple(&s, 0x200c, enable, 2);
    CHECK(packet(&s, out) == sizeof(expected) + 3 && out[1] == 0x3e);
    CHECK(!memcmp(out + 3, expected, sizeof(expected)));
    CHECK(!bt_test_set_profile(&s, BT_TEST_MOUSE));
    command(&s, 0x200b, params, 7);
    cc(&s, 0x200b, 0x0c);
    simple(&s, 0x200c, disable, 2);
    simple(&s, 0x2001, zero, 8);
    simple(&s, 0x200c, enable, 2);
    quiet(&s); /* LE subevent mask. */
    simple(&s, 0x200c, disable, 2);
    init(&s, BT_TEST_BLE_DATA);
    simple(&s, 0x200b, params, 7);
    simple(&s, 0x200c, enable, 2);
    CHECK(packet(&s, out) == 46 && out[1] == 0x3e && out[13] == 31);
    CHECK(out[17] == 17 && out[18] == 7 && out[35] == 9 && out[36] == 9);
    CHECK(!memcmp(out + 37, "QEMUData", 8));
    simple(&s, 0x200c, disable, 2);
    simple(&s, 0x0c01, zero, 8);
    simple(&s, 0x200c, enable, 2);
    quiet(&s); /* Global LE Meta event mask. */
}

static void test_le_connection(void)
{
    BtTest s;
    uint8_t create[25] = { 0x10, 0, 0x10, 0, 0, 0, 3, 0, 0, 0, 0, 2, 0,
                           0x18, 0, 0x28, 0, 0, 0, 0xc8, 0, 0, 0, 0, 0 };
    const uint8_t handle[] = { 1, 0 };
    uint8_t out[259];
    init(&s, BT_TEST_BLE_SENSOR);
    create[19] = 10; /* Equality timeout*4 == max interval is invalid. */
    command(&s, 0x200d, create, 25);
    cs(&s, 0x200d, 0x12);
    CHECK(!s.linked);
    le_create(&s, true);
    CHECK(!bt_test_set_profile(&s, BT_TEST_BLE_DATA));
    command(&s, 0x200d, create, 25);
    cs(&s, 0x200d, 0x0c);
    command(&s, 0x2016, handle, 2);
    cs(&s, 0x2016, 0);
    CHECK(packet(&s, out) == 15 && out[1] == 0x3e && out[3] == 4 && out[4] == 0);
    for (unsigned i = 7; i < 15; i++) {
        CHECK(out[i] == 0);
    }
    CHECK(bt_test_disconnect(&s));
    CHECK(packet(&s, out) == 7 && out[1] == 5);
    CHECK(bt_test_set_scenario(&s, BT_TEST_REJECT_CONNECTION));
    le_create(&s, false);
    CHECK(bt_test_set_scenario(&s, BT_TEST_CONFIRM));
    create[19] = 0xc8;
    create[6] = 0x77;
    command(&s, 0x200d, create, 25);
    cs(&s, 0x200d, 0);
    CHECK(packet(&s, out) == 22 && out[4] == 0x3e && !s.linked);
    quiet(&s);
}

static void test_att_sensor_discovery(void)
{
    BtTest s;
    const uint8_t mtu[] = { 2, 0xff, 0 }, mtu_rsp[] = { 3, 23, 0 };
    const uint8_t services[] = { 0x10, 1, 0, 0xff, 0xff, 0, 0x28 };
    const uint8_t first[] = { 0x11, 6, 1, 0, 5, 0, 0, 0x18,
                              6, 0, 8, 0, 1, 0x18, 9, 0, 12, 0, 0x0f, 0x18 };
    const uint8_t tail[] = { 0x10, 13, 0, 0xff, 0xff, 0, 0x28 };
    const uint8_t last[] = { 0x11, 6, 13, 0, 15, 0, 0x1a, 0x18 };
    const uint8_t chars[] = { 8, 9, 0, 15, 0, 3, 0x28 };
    const uint8_t declarations[] = { 9, 7, 10, 0, 0x12, 11, 0, 0x19, 0x2a,
                                     14, 0, 2, 15, 0, 0x6e, 0x2a };
    const uint8_t find[] = { 4, 11, 0, 15, 0 };
    const uint8_t info[] = { 5, 1, 11, 0, 0x19, 0x2a, 12, 0, 2, 0x29,
                              13, 0, 0, 0x28, 14, 0, 3, 0x28, 15, 0, 0x6e, 0x2a };
    const uint8_t by_value[] = { 6, 1, 0, 0xff, 0xff, 0, 0x28, 0x0f, 0x18 };
    const uint8_t handles[] = { 7, 9, 0, 12, 0 };
    init(&s, BT_TEST_BLE_SENSOR);
    le_create(&s, true);
    att(&s, mtu, sizeof(mtu), mtu_rsp, sizeof(mtu_rsp));
    att(&s, services, sizeof(services), first, sizeof(first));
    att(&s, tail, sizeof(tail), last, sizeof(last));
    att(&s, chars, sizeof(chars), declarations, sizeof(declarations));
    att(&s, find, sizeof(find), info, sizeof(info));
    att(&s, by_value, sizeof(by_value), handles, sizeof(handles));
    quiet(&s);
}

static void test_att_data_discovery(void)
{
    BtTest s;
    const uint8_t service_uuid[] = { 1, 0, 0x54, 0x53, 0x45, 0x54, 0x16, 0x9b,
                                    0x3a, 0x4f, 0x2d, 0x7a, 0, 0xb1, 0x57, 0x7e };
    const uint8_t value_uuid[] = { 2, 0, 0x54, 0x53, 0x45, 0x54, 0x16, 0x9b,
                                  0x3a, 0x4f, 0x2d, 0x7a, 0, 0xb1, 0x57, 0x7e };
    const uint8_t group[] = { 0x10, 9, 0, 12, 0, 0, 0x28 };
    const uint8_t chars[] = { 8, 9, 0, 12, 0, 3, 0x28 };
    const uint8_t find[] = { 4, 11, 0, 12, 0 };
    const uint8_t next[] = { 4, 12, 0, 12, 0 }, cccd[] = { 5, 1, 12, 0, 2, 0x29 };
    uint8_t response[23], request[23];
    init(&s, BT_TEST_BLE_DATA);
    le_create(&s, true);
    response[0] = 0x11;
    response[1] = 20;
    wr16(response + 2, 9);
    wr16(response + 4, 12);
    memcpy(response + 6, service_uuid, 16);
    att(&s, group, sizeof(group), response, 22);
    response[0] = 9;
    response[1] = 21;
    wr16(response + 2, 10);
    response[4] = 0x1e;
    wr16(response + 5, 11);
    memcpy(response + 7, value_uuid, 16);
    att(&s, chars, sizeof(chars), response, 23);
    response[0] = 5;
    response[1] = 2;
    wr16(response + 2, 11);
    memcpy(response + 4, value_uuid, 16);
    att(&s, find, sizeof(find), response, 20);
    att(&s, next, sizeof(next), cccd, sizeof(cccd));
    /* Bluetooth base-UUID equivalence for the 16-bit Characteristic type. */
    request[0] = 8;
    wr16(request + 1, 9);
    wr16(request + 3, 12);
    memcpy(request + 5, (const uint8_t[]){
        0xfb, 0x34, 0x9b, 0x5f, 0x80, 0, 0, 0x80,
        0, 0x10, 0, 0, 3, 0x28, 0, 0 }, 16);
    sdu(&s, 4, request, 21);
    CHECK(read_sdu(&s, 4, response) == 23 && response[1] == 21);
    CHECK(!memcmp(response + 7, value_uuid, 16));
    quiet(&s);
}

static void test_att_errors(void)
{
    BtTest s;
    static const struct {
        uint8_t request[23], response[5];
        unsigned length;
    } cases[] = {
        { { 2, 22, 0 }, { 1, 2, 0, 0, 4 }, 3 },
        { { 4, 0, 0, 15, 0 }, { 1, 4, 0, 0, 1 }, 5 },
        { { 4, 15, 0, 14, 0 }, { 1, 4, 15, 0, 1 }, 5 },
        { { 4, 16, 0, 17, 0 }, { 1, 4, 16, 0, 0x0a }, 5 },
        { { 8, 1, 0, 15, 0, 0x99, 0x99 }, { 1, 8, 1, 0, 0x0a }, 7 },
        { { 0x10, 1, 0, 15, 0, 3, 0x28 }, { 1, 0x10, 1, 0, 0x10 }, 7 },
        { { 0x0a, 0, 0 }, { 1, 0x0a, 0, 0, 1 }, 3 },
        { { 0x0a, 16, 0 }, { 1, 0x0a, 16, 0, 1 }, 3 },
        { { 0x0a, 11 }, { 1, 0x0a, 0, 0, 4 }, 2 },
        { { 0x0c, 11, 0, 2, 0 }, { 1, 0x0c, 11, 0, 7 }, 5 },
        { { 0x12, 11, 0, 99 }, { 1, 0x12, 11, 0, 3 }, 4 },
        { { 0x12, 12, 0, 1 }, { 1, 0x12, 12, 0, 0x0d }, 4 },
        { { 0x12, 12, 0, 2, 0 }, { 1, 0x12, 12, 0, 0x13 }, 5 },
        { { 0x12, 12, 0, 0, 1 }, { 1, 0x12, 12, 0, 0x13 }, 5 },
        { { 0x16, 11, 0, 0, 0, 1 }, { 1, 0x16, 0, 0, 6 }, 6 },
        { { 0x18, 1 }, { 1, 0x18, 0, 0, 6 }, 2 },
    };
    const uint8_t blob[] = { 0x0c, 11, 0, 1, 0 }, empty = 0x0d;
    const uint8_t signed_write[] = { 0xd2, 12, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    const uint8_t command_bad[] = { 0x52, 12, 0, 0xff, 0xff };
    init(&s, BT_TEST_BLE_SENSOR);
    le_create(&s, true);
    for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        att(&s, cases[i].request, cases[i].length, cases[i].response, 5);
        quiet(&s);
    }
    att(&s, blob, sizeof(blob), &empty, 1);
    sdu(&s, 4, signed_write, sizeof(signed_write));
    quiet(&s);
    sdu(&s, 4, command_bad, sizeof(command_bad));
    quiet(&s);
    CHECK(s.le.cccd == 0 && !s.encrypted && !s.authenticated);
}

static void test_sensor(void)
{
    BtTest s;
    uint8_t out[259];
    const uint8_t battery = 100, initial_temp[] = { 0xd0, 7 };
    const uint8_t changed = 73, negative_temp[] = { 0x2e, 0xfb };
    const uint8_t notification[] = { 0x1b, 11, 0, 73 }, unknown[] = { 0, 0x80 };
    const uint8_t cccd_off[] = { 0, 0 };
    init(&s, BT_TEST_BLE_SENSOR);
    le_create(&s, true);
    read_value(&s, 11, &battery, 1);
    read_value(&s, 15, initial_temp, 2);
    read_value(&s, 12, cccd_off, 2);
    CHECK(!bt_test_sensor(&s, 101, 0));
    CHECK(!bt_test_sensor(&s, 100, -27316));
    CHECK(!bt_test_sensor(&s, 100, 32768));
    subscribe(&s, true);
    CHECK(bt_test_sensor(&s, 73, -1234));
    expect_sdu(&s, 4, notification, 4);
    read_value(&s, 11, &changed, 1);
    read_value(&s, 15, negative_temp, 2);
    CHECK(bt_test_sensor(&s, 73, INT16_MIN));
    quiet(&s); /* Battery unchanged: no spurious Battery Level notification. */
    read_value(&s, 15, unknown, 2);
    for (unsigned i = 0; i < 16; i++) {
        CHECK(bt_test_sensor(&s, i, (int)i));
    }
    CHECK(!bt_test_sensor(&s, 99, 99));
    CHECK(s.le.battery == 15 && s.le.temperature == 15);
    for (unsigned i = 0; i < 16; i++) {
        CHECK(read_sdu(&s, 4, out) == 4 && out[3] == i);
    }
    subscribe(&s, false);
    CHECK(bt_test_sensor(&s, 0, -27315));
    CHECK(bt_test_sensor(&s, 100, 32767));
    quiet(&s);
    CHECK(bt_test_disconnect(&s));
    CHECK(packet(&s, out) == 7 && out[1] == 5 && s.le.cccd == 0);
    le_create(&s, true);
    read_value(&s, 12, cccd_off, 2);
    CHECK(s.le.battery == 100 && s.le.temperature == 32767);
    bt_test_reset(&s);
    CHECK(s.profile == BT_TEST_BLE_SENSOR && !s.linked && !s.le.cccd);
    CHECK(s.le.battery == 100 && s.le.temperature == 2000);
}

static void test_data(void)
{
    BtTest s;
    uint8_t request[23] = { 0x12, 11, 0 }, value[20], response[23];
    uint8_t too_large[21] = { 0 };
    const uint8_t ack = 0x13, initial = 0x0b;
    const uint8_t blob[] = { 0x0c, 11, 0, 18, 0 };
    init(&s, BT_TEST_BLE_DATA);
    le_create(&s, true);
    sdu(&s, 4, (const uint8_t[]){ 0x0a, 11, 0 }, 3);
    expect_sdu(&s, 4, &initial, 1);
    for (unsigned i = 0; i < 20; i++) {
        value[i] = i; /* Includes H4 indicators inside payload, no resync. */
    }
    CHECK(!bt_test_data(&s, too_large, 21) && !bt_test_data(&s, NULL, 1));
    CHECK(bt_test_data(&s, value, 20));
    quiet(&s);
    read_value(&s, 11, value, 20);
    subscribe(&s, true);
    memcpy(request + 3, value, 20);
    att(&s, request, 23, &ack, 1);
    response[0] = 0x1b;
    wr16(response + 1, 11);
    memcpy(response + 3, value, 20);
    expect_sdu(&s, 4, response, 23);
    request[0] = 0x52;
    request[3] = 0xff;
    sdu(&s, 4, request, 4);
    expect_sdu(&s, 4, (const uint8_t[]){ 0x1b, 11, 0, 0xff }, 4);
    quiet(&s); /* Write Command has no Write Response. */
    subscribe(&s, false);
    sdu(&s, 4, request, 23);
    quiet(&s);
    read_value(&s, 11, request + 3, 20);
    att(&s, blob, 5, (const uint8_t[]){ 0x0d, 18, 19 }, 3);
    CHECK(bt_test_data(&s, NULL, 0));
    read_value(&s, 11, value, 0);
}

static void test_data_queue_atomicity(void)
{
    BtTest s;
    uint8_t value, out[128];
    const uint8_t write[] = { 0x12, 11, 0, 0xaa };
    const uint8_t resources[] = { 1, 0x12, 11, 0, 0x11 };
    init(&s, BT_TEST_BLE_DATA);
    le_create(&s, true);
    subscribe(&s, true);
    for (unsigned i = 0; i < 15; i++) {
        value = i;
        CHECK(bt_test_data(&s, &value, 1));
    }
    /* A response plus echo requires two slots: reject before mutation. */
    sdu(&s, 4, write, sizeof(write));
    CHECK(s.le.data[0] == 14 && s.acl.count == 16 && !s.fault);
    value = 0xbb;
    CHECK(!bt_test_data(&s, &value, 1) && s.le.data[0] == 14);
    for (unsigned i = 0; i < 15; i++) {
        CHECK(read_sdu(&s, 4, out) == 4 && out[0] == 0x1b && out[3] == i);
    }
    expect_sdu(&s, 4, resources, 5);
    for (unsigned i = 0; i < 16; i++) {
        value = i;
        CHECK(bt_test_data(&s, &value, 1));
    }
    /* Unreliable Write Command cannot emit an error or corrupt held value. */
    sdu(&s, 4, (const uint8_t[]){ 0x52, 11, 0, 0xcc }, 4);
    CHECK(s.le.data[0] == 15 && s.acl.count == 16 && !s.fault);
    for (unsigned i = 0; i < 16; i++) {
        CHECK(read_sdu(&s, 4, out) == 4 && out[3] == i);
    }
    quiet(&s);
}

static void test_le_fragmentation_and_credits(void)
{
    BtTest s;
    uint8_t out[259], assembled[32], value[20];
    const uint8_t host[] = { 3, 0, 0xff, 1, 0, 0, 0 }, flow = 1;
    const uint8_t done[] = { 1, 1, 0, 1, 0 };
    const uint8_t first[] = { 3, 0, 4, 0, 0x0a }, rest[] = { 11, 0 };
    unsigned used = 0, chunks = 0;
    init(&s, BT_TEST_BLE_DATA);
    simple(&s, 0x0c33, host, 7);
    simple(&s, 0x0c31, &flow, 1);
    le_create(&s, true);
    for (unsigned i = 0; i < 20; i++) {
        value[i] = i + 1;
    }
    CHECK(bt_test_data(&s, value, 20));
    /* LE PB=0 starts an SDU; PB=1 continues the ATT payload. */
    acl(&s, 0, first, sizeof(first));
    quiet(&s);
    acl(&s, 1, rest, sizeof(rest));
    while (used < 25) {
        unsigned n = packet(&s, out), length;
        CHECK(n >= 6 && out[0] == 2);
        CHECK(rd16(out + 1) == (chunks ? 0x1001u : 0x2001u));
        length = rd16(out + 3);
        CHECK(length <= 3 && n == length + 5);
        memcpy(assembled + used, out + 5, length);
        used += length;
        chunks++;
        quiet(&s); /* Host has exactly one outstanding fragment. */
        command(&s, 0x0c35, done, 5);
        CHECK(s.command_ready && !s.host_pending);
    }
    CHECK(chunks == 9 && rd16(assembled) == 21 && rd16(assembled + 2) == 4);
    CHECK(assembled[4] == 0x0b && !memcmp(assembled + 5, value, 20));
    quiet(&s);
    /* PB=2 is not a valid host-to-controller LE first packet. */
    acl(&s, 2, (const uint8_t[]){ 3, 0, 4, 0, 0x0a, 11, 0 }, 7);
    quiet(&s);
}

static void test_reset_and_isolation(void)
{
    BtTest a, b;
    uint8_t out[259];
    const uint8_t value[] = { 1, 2, 3 }, bad = 0xff;
    init(&a, BT_TEST_BLE_DATA);
    init(&b, BT_TEST_BLE_SENSOR);
    le_create(&a, true);
    le_create(&b, true);
    subscribe(&a, true);
    CHECK(bt_test_data(&a, value, 3));
    CHECK(bt_test_sensor(&b, 50, 1000));
    bt_test_feed(&a, &bad, 1);
    CHECK(a.fault && !a.linked && !b.fault && b.linked);
    CHECK(packet(&a, out) == 4 && out[1] == 0x10);
    CHECK(!bt_test_data(&a, value, 3) && !bt_test_set_profile(&a, BT_TEST_MOUSE));
    bt_test_reset(&a);
    CHECK(a.profile == BT_TEST_BLE_DATA && !a.le.data_length && !a.le.cccd);
    CHECK(!a.fault && a.command_ready && b.le.battery == 50 && b.linked);
    CHECK(bt_test_set_profile(&a, BT_TEST_KEYBOARD));
    CHECK(a.profile == BT_TEST_KEYBOARD && a.scenario == BT_TEST_CONFIRM);
    quiet(&a);
    quiet(&b);
}

static void test_le_scan_defaults(void)
{
    BtTest s;
    uint8_t wire[259];
    const uint8_t enable[] = { 1, 1 };
    init(&s, BT_TEST_BLE_SENSOR);
    /* Core7.8.10 defaults: passive, interval/window0x10, public, no filter. */
    command(&s, 0x200c, enable, sizeof(enable));
    CHECK(packet(&s, wire) == 7 && wire[1] == 0x0e && rd16(wire + 4) == 0x200c);
    printf("# le-scan-defaults status=%u\n", wire[6]);
    CHECK(wire[6] == 0);
    CHECK(packet(&s, wire) == 37 && wire[1] == 0x3e && wire[3] == 2);
    quiet(&s);
}

static void test_le_scan_disable_filter(void)
{
    BtTest s;
    uint8_t wire[259];
    const uint8_t parameters[] = { 0, 0x10, 0, 0x10, 0, 0, 0 };
    const uint8_t enable[] = { 1, 1 }, disable[] = { 0, 0xff };
    init(&s, BT_TEST_BLE_SENSOR);
    simple(&s, 0x200b, parameters, sizeof(parameters));
    simple(&s, 0x200c, enable, sizeof(enable));
    CHECK(packet(&s, wire) == 37 && wire[1] == 0x3e && wire[3] == 2);
    /* Core7.8.11: Filter_Duplicates is ignored when disabling scanning. */
    command(&s, 0x200c, disable, sizeof(disable));
    CHECK(packet(&s, wire) == 7 && wire[1] == 0x0e && rd16(wire + 4) == 0x200c);
    printf("# le-scan-disable-filter status=%u\n", wire[6]);
    CHECK(wire[6] == 0);
    CHECK(!s.le.scanning);
    quiet(&s);
}

int main(int argc, char **argv)
{
    static const struct { const char *name; void (*run)(void); } tests[] = {
        { "profile-registry", test_registry },
        { "classic-boot-mouse", test_mouse },
        { "le-capabilities", test_le_capabilities },
        { "le-scan-masks", test_le_scan },
        { "le-connect-negatives", test_le_connection },
        { "att-sensor-discovery", test_att_sensor_discovery },
        { "att-data-discovery", test_att_data_discovery },
        { "att-errors-commands", test_att_errors },
        { "sensor-state-notifications", test_sensor },
        { "data-read-write-notify", test_data },
        { "data-queue-atomicity", test_data_queue_atomicity },
        { "le-fragments-credits", test_le_fragmentation_and_credits },
        { "profile-reset-isolation", test_reset_and_isolation },
        { "le-scan-defaults", test_le_scan_defaults },
        { "le-scan-disable-filter", test_le_scan_disable_filter },
    };
    unsigned first = 0, last = sizeof(tests) / sizeof(tests[0]);
    for (int arg = 1; arg < argc; arg++) {
        if (!strcmp(argv[arg], "--baseline")) {
            last = 13;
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
        } else {
            return 2;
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

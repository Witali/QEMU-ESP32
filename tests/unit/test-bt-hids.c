/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef BT_TEST_STANDALONE
#include "qemu/osdep.h"
#endif
#include "chardev/bt-test.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned checks;
#define CHECK(c) do { checks++; if (!(c)) { \
    fprintf(stderr, "HIDS line%d: %s\n", __LINE__, #c); exit(1); \
} } while (0)
static unsigned rd(const uint8_t *p) { return p[0] | ((unsigned)p[1] << 8); }

static unsigned packet(BtTest *s, uint8_t p[259])
{
    if (!bt_test_read(s, p, 1)) { return 0; }
    CHECK(p[0] == 2 || p[0] == 4);
    unsigned header = p[0] == 2 ? 5 : 3;
    for (unsigned i = 1; i < header; i++) { CHECK(bt_test_read(s, p + i, 1) == 1); }
    unsigned n = header + (p[0] == 2 ? rd(p + 3) : p[2]);
    CHECK(n <= 259);
    for (unsigned i = header; i < n; i++) { CHECK(bt_test_read(s, p + i, 1) == 1); }
    return n;
}

static void command(BtTest *s, unsigned op, const uint8_t *p, unsigned n)
{
    uint8_t wire[259] = { 1, op, op >> 8, n }, out[259];
    if (n) { memcpy(wire + 4, p, n); }
    bt_test_feed(s, wire, n + 4);
    CHECK(packet(s, out) >= 7 && out[0] == 4 && out[1] == 0x0e);
    CHECK(out[3] == 1 && rd(out + 4) == op && out[6] == 0);
}

static void encrypt(BtTest *s, bool matching, unsigned status)
{
    uint8_t wire[32] = { 1,0x19,0x20,28,1,0 }, out[259];
    for (unsigned i = 0; i < 16; i++) { wire[16 + i] = 0x31 + i; }
    if (!matching) { wire[16] ^= 1; }
    bt_test_feed(s, wire, sizeof(wire));
    CHECK(packet(s, out) == 7 && out[1] == 0x0f && !out[3] && rd(out + 5) == 0x2019);
    const uint8_t event[] = { 4,8,4,status,1,0,status == 0 };
    CHECK(packet(s, out) == sizeof(event) && !memcmp(out, event, sizeof(event)));
    CHECK(s->encrypted == (status == 0) && s->authenticated == (status == 0));
}

static void init_scenario(BtTest *s, bool encrypted, BtTestScenario scenario)
{
    const uint8_t mask[8] = { 0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff };
    bt_test_init(s); CHECK(bt_test_set_profile(s, BT_TEST_BLE_KEYBOARD));
    CHECK(bt_test_set_scenario(s, scenario));
    command(s, 0x0c03, NULL, 0); command(s, 0x0c01, mask, 8);
    const uint8_t create[] = { 1,0x0d,0x20,25,0x10,0,0x10,0,0,0,
        5,0,0,0,0,2,0,6,0,12,0,0,0,200,0,0,0,0,0 };
    uint8_t out[259]; bt_test_feed(s, create, sizeof(create));
    CHECK(packet(s, out) == 7 && out[1] == 0x0f && !out[3] && rd(out + 5) == 0x200d);
    CHECK(packet(s, out) == 22 && out[1] == 0x3e && out[3] == 1 && !out[4]);
    CHECK(s->linked && !s->encrypted && !s->authenticated);
    if (encrypted) { encrypt(s, true, 0); }
}

static void init(BtTest *s, bool encrypted) { init_scenario(s, encrypted, BT_TEST_CONFIRM); }

static void quiet(BtTest *s)
{
    uint8_t p[259]; CHECK(!packet(s, p) && !s->fault);
}

static void send_cid(BtTest *s, unsigned cid, const uint8_t *p, unsigned n)
{
    uint8_t wire[133] = { 2, 1, 0, n + 4, 0, n, 0, 4, 0 }, out[259];
    wire[7] = cid; wire[8] = cid >> 8;
    CHECK(n <= 124); memcpy(wire + 9, p, n);
    bt_test_feed(s, wire, n + 9);
    const uint8_t done[] = { 4,0x13,5,1,1,0,1,0 };
    CHECK(packet(s, out) == sizeof(done) && !memcmp(out, done, sizeof(done)));
}

static void hids_send(BtTest *s, const uint8_t *p, unsigned n) { send_cid(s, 4, p, n); }

static unsigned receive(BtTest *s, uint8_t out[128])
{
    uint8_t p[259]; unsigned n = packet(s, p);
    CHECK(n >= 9 && p[0] == 2 && rd(p + 1) == 0x2001);
    CHECK(rd(p + 3) == n - 5 && rd(p + 5) == n - 9 && rd(p + 7) == 4);
    memcpy(out, p + 9, n - 9); return n - 9;
}

static void expect(BtTest *s, const uint8_t *request, unsigned n,
                    const uint8_t *response, unsigned m)
{
    uint8_t out[128]; hids_send(s, request, n);
    CHECK(receive(s, out) == m && !memcmp(out, response, m)); quiet(s);
}

static void read_value(BtTest *s, unsigned h, const uint8_t *value, unsigned n)
{
    const uint8_t request[] = { 0x0a,h,h >> 8 };
    uint8_t response[23] = { 0x0b };
    CHECK(n <= 22); memcpy(response + 1, value, n);
    expect(s, request, 3, response, n + 1);
}

static void subscribe(BtTest *s, unsigned h, unsigned value)
{
    const uint8_t request[] = { 0x12,h,0,value,0 }, response = 0x13;
    expect(s, request, 5, &response, 1);
}

static void write_command(BtTest *s, unsigned h, unsigned value)
{
    const uint8_t p[] = { 0x52,h,0,value }; hids_send(s, p, sizeof(p)); quiet(s);
}

static void test_discovery(void)
{
    BtTest s; uint8_t out[128]; init(&s, false);
    const uint8_t request[] = { 0x10,1,0,0xff,0xff,0,0x28 };
    const uint8_t expected[] = { 0x11,6,1,0,5,0,0,0x18,6,0,8,0,1,0x18,9,0,12,0,0x0f,0x18 };
    expect(&s, request, 7, expected, sizeof(expected));
    const uint8_t hid[] = { 6,1,0,0xff,0xff,0,0x28,0x12,0x18 };
    const uint8_t found[] = { 7,16,0,37,0 };
    expect(&s, hid, 9, found, sizeof(found));
    const uint8_t chars[] = { 8,18,0,37,0,3,0x28 };
    hids_send(&s, chars, 7);
    CHECK(receive(&s, out) == 23 && out[0] == 9 && out[1] == 7);
    const uint8_t first[] = { 18,0,2,19,0,0x4a,0x2a };
    CHECK(!memcmp(out + 2, first, sizeof(first)));
    const uint8_t incl[] = { 8,17,0,17,0,2,0x28 };
    const uint8_t included[] = { 9,8,17,0,9,0,12,0,0x0f,0x18 };
    expect(&s, incl, 7, included, sizeof(included));
    const uint8_t protected_read[] = { 0x0a,27,0 }, denied[] = { 1,0x0a,27,0,0x0f };
    expect(&s, protected_read, 3, denied, 5);
    const uint8_t blob[] = { 0x0c,21,0,0,0 }, blob_denied[] = { 1,0x0c,21,0,0x0f };
    const uint8_t typed[] = { 8,27,0,27,0,0x4d,0x2a }, typed_denied[] = { 1,8,27,0,0x0f };
    expect(&s, blob, 5, blob_denied, 5); expect(&s, typed, 7, typed_denied, 5);
    const uint8_t keys[6] = { 4 }; CHECK(!bt_test_keys(&s, 0, keys));
    const uint8_t pairing[] = { 1,3,0,0x0d,16,3,3 };
    const uint8_t failed[] = { 2,1,0x20,6,0,2,0,6,0,5,5 };
    uint8_t wire[259]; send_cid(&s, 6, pairing, sizeof(pairing));
    CHECK(packet(&s, wire) == sizeof(failed) && !memcmp(wire, failed, sizeof(failed)));
    CHECK(!s.encrypted && !s.authenticated);
    encrypt(&s, false, 6);
    expect(&s, protected_read, 3, denied, 5);
    encrypt(&s, true, 0);
    /* Negative ATT permission injection, not a successful controller/host
     * authentication transcript. The guest separately tests auth0 store state. */
    s.authenticated = false;
    const uint8_t auth_denied[] = { 1,0x0a,27,0,5 };
    expect(&s, protected_read, 3, auth_denied, 5);
    init_scenario(&s, false, BT_TEST_REJECT_ENCRYPTION); encrypt(&s, true, 5);
    const uint8_t disconnected[] = {4,5,4,0,1,0,5};
    CHECK(packet(&s, wire) == sizeof(disconnected) && !memcmp(wire, disconnected, sizeof(disconnected)));
    CHECK(!s.linked && !bt_test_keys(&s, 0, keys)); quiet(&s);
}

static void test_map(void)
{
    BtTest s; uint8_t map[80], out[128]; unsigned length = 0; init(&s, true);
    for (unsigned offset = 0;; offset += 22) {
        const uint8_t request[] = { 0x0c,21,0,offset,0 };
        hids_send(&s, request, sizeof(request)); unsigned n = receive(&s, out);
        CHECK(n && out[0] == 0x0d && length + n - 1 <= sizeof(map));
        memcpy(map + length, out + 1, n - 1); length += n - 1;
        if (n < 23) { break; }
    }
    CHECK(length == 66 && map[0] == 5 && map[1] == 1 && map[3] == 6 && map[65] == 0xc0);
    unsigned size = 0, count = 0, id = 0, input = 0, output = 0;
    for (unsigned i = 0; i < length;) {
        unsigned tag = map[i++], bytes = (tag & 3) == 3 ? 4 : tag & 3, value = 0;
        CHECK(i + bytes <= length);
        for (unsigned j = 0; j < bytes; j++) { value |= (unsigned)map[i++] << (8 * j); }
        if ((tag & 0xfc) == 0x74) { size = value; }
        if ((tag & 0xfc) == 0x94) { count = value; }
        if ((tag & 0xfc) == 0x84) { id = value; CHECK(id == 1); }
        if ((tag & 0xfc) == 0x80) { CHECK(id == 1); input += size * count; }
        if ((tag & 0xfc) == 0x90) { CHECK(id == 1); output += size * count; }
    }
    CHECK(input == 64 && output == 8);
    const uint8_t input_ref[] = { 1,1 }, output_ref[] = { 1,2 }, info[] = { 0x11,1,0,0 };
    read_value(&s, 29, input_ref, 2); read_value(&s, 32, output_ref, 2); read_value(&s, 19, info, 4);
}

static void test_input(void)
{
    BtTest s; uint8_t out[128]; init(&s, true);
    const uint8_t keys[6] = {4}, zero[6] = {0}, duplicate[6] = {4,4}, invalid[6] = {224};
    CHECK(!bt_test_keys(&s, 2, keys)); subscribe(&s, 28, 1);
    CHECK(!bt_test_keys(&s, 0, duplicate) && !bt_test_keys(&s, 0, invalid));
    CHECK(bt_test_keys(&s, 2, keys));
    const uint8_t pressed[] = { 0x1b,27,0,2,0,4,0,0,0,0,0 };
    CHECK(receive(&s, out) == sizeof(pressed) && !memcmp(out, pressed, sizeof(pressed)));
    read_value(&s, 27, pressed + 3, 8); read_value(&s, 34, pressed + 3, 8);
    CHECK(bt_test_keys(&s, 0, zero)); CHECK(receive(&s, out) == 11);
    for (unsigned i = 3; i < 11; i++) { CHECK(!out[i]); }
    write_command(&s, 25, 0); CHECK(!bt_test_keys(&s, 0, keys));
    subscribe(&s, 35, 1); CHECK(bt_test_keys(&s, 0, keys));
    CHECK(receive(&s, out) == 11 && out[1] == 34 && out[5] == 4);
    write_command(&s, 23, 0); CHECK(!bt_test_keys(&s, 0, zero));
    write_command(&s, 23, 1); CHECK(bt_test_keys(&s, 0, zero)); CHECK(receive(&s, out) == 11);
    CHECK(s.reports == 4);
}

static void test_output_errors(void)
{
    BtTest s; init(&s, true);
    const uint8_t write[] = { 0x12,31,0,3 }, ok = 0x13;
    expect(&s, write, 4, &ok, 1); const uint8_t leds = 3;
    read_value(&s, 31, &leds, 1); read_value(&s, 37, &leds, 1);
    const uint8_t too_many[] = { 0x12,31,0,32 }, denied[] = { 1,0x12,31,0,0x13 };
    expect(&s, too_many, 4, denied, 5);
    const uint8_t protocol_request[] = { 0x12,25,0,0 }, no_request[] = { 1,0x12,25,0,3 };
    expect(&s, protocol_request, 4, no_request, 5); CHECK(s.le.protocol == 1);
    uint64_t errors = s.errors;
    write_command(&s, 25, 2); CHECK(s.le.protocol == 1 && s.errors == errors + 1);
    const uint8_t read_control[] = { 0x0a,23,0 }, no_read[] = { 1,0x0a,23,0,2 };
    expect(&s, read_control, 3, no_read, 5);
    for (unsigned h = 0; h < 3; h++) {
        const unsigned handle[] = { 0,38,0xffff };
        const uint8_t request[] = { 0x0a,handle[h],handle[h] >> 8 };
        const uint8_t error[] = { 1,0x0a,handle[h],handle[h] >> 8,1 };
        expect(&s, request, 3, error, 5);
    }
    const uint8_t offset[] = { 0x0c,21,0,67,0 }, bad_offset[] = { 1,0x0c,21,0,7 };
    expect(&s, offset, 5, bad_offset, 5);
    const uint8_t end[] = { 0x0c,21,0,66,0 }, empty = 0x0d;
    expect(&s, end, 5, &empty, 1);
}

static void test_bounds_reset(void)
{
    BtTest s, other; uint8_t out[128]; const uint8_t keys[6] = {4};
    init(&s, true); init(&other, true); subscribe(&s, 28, 1);
    CHECK(!bt_test_keys(&other, 0, keys));
    for (unsigned i = 0; i < 16; i++) { CHECK(bt_test_keys(&s, i, keys)); }
    uint8_t held[8]; memcpy(held, s.keyboard, 8);
    CHECK(!bt_test_keys(&s, 0, keys) && !memcmp(held, s.keyboard, 8) && s.reports == 16);
    for (unsigned i = 0; i < 16; i++) { CHECK(receive(&s, out) == 11 && out[3] == i); }
    CHECK(bt_test_disconnect(&s)); uint8_t p[259]; CHECK(packet(&s, p) == 7 && p[1] == 5);
    CHECK(!s.le.hid_cccd[0] && !s.le.hid_cccd[1] && s.le.protocol == 1 && !s.keyboard[0]);
    CHECK(!bt_test_keys(&s, 0, keys)); bt_test_reset(&s);
    CHECK(s.profile == BT_TEST_BLE_KEYBOARD && s.le.protocol == 1 && s.command_ready);
}

static void test_find_filter(void)
{
    BtTest s; uint8_t out[128]; init(&s, false);
    const uint8_t request[] = { 6,27,0,27,0,0x4d,0x2a,0,0,0,0,0,0,0,0 };
    const uint8_t expected[] = { 1,6,27,0,0x0a };
    hids_send(&s, request, sizeof(request)); unsigned n = receive(&s, out);
    CHECK(n == 5);
    fprintf(stderr, "# find-filter error=%u\n", out[4]);
    CHECK(!memcmp(out, expected, sizeof(expected)));
}

typedef struct EntropyFixture { unsigned calls; bool fail; } EntropyFixture;

static bool test_entropy(void *opaque, uint8_t bytes[8])
{
    EntropyFixture *fixture = opaque;
    ++fixture->calls;
    for (unsigned i = 0; i < 8; i++) { bytes[i] = (uint8_t)(0x40 + i + fixture->calls); }
    /* Deliberately write partial/unusable test data even on failure. */
    return !fixture->fail;
}

static void rand_request(BtTest *s)
{
    const uint8_t request[] = {1,0x18,0x20,0};
    bt_test_feed(s, request, sizeof(request));
}

static void rand_result(BtTest *s, unsigned status, unsigned call)
{
    uint8_t out[259];
    const uint8_t prefix[] = {4,0x0e,12,1,0x18,0x20,status};
    CHECK(packet(s, out) == 15 && !memcmp(out, prefix, sizeof(prefix)));
    for (unsigned i = 0; i < 8; i++) {
        CHECK(out[7 + i] == (status ? 0 : (uint8_t)(0x40 + i + call)));
    }
    CHECK(s->command_ready);
}

static void test_rand(void)
{
    BtTest s, other; uint8_t out[259]; EntropyFixture fixture = {0};
    bt_test_init(&s); CHECK(bt_test_set_profile(&s, BT_TEST_BLE_KEYBOARD));
    rand_request(&s); rand_result(&s, 3, 0); /* No provider is an honest error. */
    bt_test_bind_entropy(&s, test_entropy, &fixture);
    const uint8_t disabled_mask[8] = {0};
    command(&s, 0x0c01, disabled_mask, sizeof(disabled_mask));
    rand_request(&s);
    /* Drain only the prefix: the command credit is not yet returned. */
    for (unsigned i = 0; i < 6; i++) { CHECK(bt_test_read(&s, out + i, 1) == 1); }
    CHECK(!s.command_ready && fixture.calls == 1);
    rand_request(&s); CHECK(fixture.calls == 1);
    for (unsigned i = 6; i < 15; i++) { CHECK(bt_test_read(&s, out + i, 1) == 1); }
    const uint8_t prefix[] = {4,0x0e,12,1,0x18,0x20,0};
    CHECK(!memcmp(out, prefix, sizeof(prefix)) && s.command_ready);
    for (unsigned i = 0; i < 8; i++) { CHECK(out[7 + i] == (uint8_t)(0x41 + i)); }
    const uint8_t no_credit[] = {4,0x0f,4,0x0c,0,0x18,0x20};
    CHECK(packet(&s, out) == sizeof(no_credit) && !memcmp(out, no_credit, sizeof(no_credit)));
    fixture.fail = true;
    rand_request(&s); rand_result(&s, 3, 0); CHECK(fixture.calls == 2);
    fixture.fail = false;
    const uint8_t malformed[] = {1,0x18,0x20,1,0};
    bt_test_feed(&s, malformed, sizeof(malformed));
    CHECK(packet(&s, out) == 7 && out[6] == 0x12 && fixture.calls == 2);
    command(&s, 0x0c03, NULL, 0); /* HCI Reset preserves the provider. */
    rand_request(&s); rand_result(&s, 0, 3);
    bt_test_reset(&s); rand_request(&s); rand_result(&s, 0, 4);
    bt_test_init(&other); CHECK(bt_test_set_profile(&other, BT_TEST_BLE_KEYBOARD));
    rand_request(&other); rand_result(&other, 3, 0); CHECK(fixture.calls == 4);
    for (unsigned profile = 0; profile < BT_TEST_BLE_KEYBOARD; ++profile) {
        bt_test_reset(&s); CHECK(bt_test_set_profile(&s, profile));
        rand_request(&s);
        CHECK(packet(&s, out) == 7 && out[6] == 1 && fixture.calls == 4);
    }
    bt_test_reset(&s); CHECK(bt_test_set_profile(&s, BT_TEST_BLE_KEYBOARD));
    rand_request(&s); rand_result(&s, 0, 5);
    quiet(&s);
}

static void test_auth_disconnect(void)
{
    for (unsigned masked = 0; masked < 2; ++masked) {
        BtTest s; uint8_t out[259];
        init_scenario(&s, false, BT_TEST_REJECT_ENCRYPTION);
        if (masked) {
            const uint8_t mask[8] = {0xef,0xff,0xff,0xff,0xff,0xff,0xff,0xff};
            command(&s, 0x0c01, mask, sizeof(mask));
        }
        encrypt(&s, true, 5);
        unsigned n = packet(&s, out);
        fprintf(stderr, "# auth-disconnect bytes=%u linked=%u\n", n, s.linked);
        if (masked) { CHECK(n == 0); }
        else {
            const uint8_t disconnected[] = {4,5,4,0,1,0,5};
            CHECK(n == sizeof(disconnected));
            CHECK(!memcmp(out, disconnected, sizeof(disconnected)));
        }
        CHECK(!s.linked && !s.encrypted && !s.authenticated && s.command_ready);
        CHECK(!bt_test_disconnect(&s)); quiet(&s);
    }
}

static void test_remote_version(void)
{
    BtTest s; uint8_t out[259]; init(&s, false);
    const uint8_t request[] = {1,0x1d,4,2,1,0};
    const uint8_t status[] = {4,0x0f,4,0,1,0x1d,4};
    const uint8_t version[] = {4,0x0c,8,0,1,0,6,0xff,0xff,2,0};
    bt_test_feed(&s, request, sizeof(request));
    unsigned n = packet(&s, out);
    fprintf(stderr, "# remote-version bytes=%u event=%u status=%u\n", n,
            n >= 2 ? out[1] : 0, n >= 7 ? out[out[1] == 0x0f ? 3 : 6] : 0);
    CHECK(n == sizeof(status) && !memcmp(out, status, sizeof(status)));
    CHECK(packet(&s, out) == sizeof(version) && !memcmp(out, version, sizeof(version)));
    CHECK(s.linked && !s.encrypted && !s.authenticated && s.command_ready); quiet(&s);

    /* A partially drained status does not mint a second command credit. */
    bt_test_feed(&s, request, sizeof(request));
    for (unsigned i = 0; i < 6; ++i) { CHECK(bt_test_read(&s, out + i, 1) == 1); }
    CHECK(!memcmp(out, status, 6) && !s.command_ready);
    bt_test_feed(&s, request, sizeof(request));
    CHECK(bt_test_read(&s, out + 6, 1) == 1 && out[6] == 4 && s.command_ready);
    CHECK(packet(&s, out) == sizeof(version) && !memcmp(out, version, sizeof(version)));
    const uint8_t busy[] = {4,0x0f,4,0x0c,0,0x1d,4};
    CHECK(packet(&s, out) == sizeof(busy) && !memcmp(out, busy, sizeof(busy)));
    quiet(&s);

    const uint8_t supported[] = {1,2,0x10,0};
    bt_test_feed(&s, supported, sizeof(supported));
    CHECK(packet(&s, out) == 71 && (out[9] & 0x80));
    /* Event Mask can suppress completion, never Command Status or credit. */
    const uint8_t mask[8] = {0xff,0xf7,0xff,0xff,0xff,0xff,0xff,0xff};
    command(&s, 0x0c01, mask, sizeof(mask));
    bt_test_feed(&s, request, sizeof(request));
    CHECK(packet(&s, out) == sizeof(status) && !memcmp(out, status, sizeof(status)));
    CHECK(s.command_ready); quiet(&s);

    /* Invalid parameter lengths/ranges use Command Status with no completion. */
    const uint8_t invalid_status[] = {4,0x0f,4,0x12,1,0x1d,4};
    const uint8_t invalid_length[] = {1,0x1d,4,1,1};
    const uint8_t invalid_range[] = {1,0x1d,4,2,0,0x0f};
    bt_test_feed(&s, invalid_length, sizeof(invalid_length));
    CHECK(packet(&s, out) == sizeof(invalid_status) && !memcmp(out, invalid_status, sizeof(invalid_status)));
    quiet(&s);
    bt_test_feed(&s, invalid_range, sizeof(invalid_range));
    CHECK(packet(&s, out) == sizeof(invalid_status) && !memcmp(out, invalid_status, sizeof(invalid_status)));
    quiet(&s);

    /* No connection and a different handle each return Unknown Connection Id. */
    const uint8_t wrong[] = {1,0x1d,4,2,2,0};
    const uint8_t unknown[] = {4,0x0f,4,2,1,0x1d,4};
    bt_test_feed(&s, wrong, sizeof(wrong));
    CHECK(packet(&s, out) == sizeof(unknown) && !memcmp(out, unknown, sizeof(unknown)));
    quiet(&s);
    command(&s, 0x0c03, NULL, 0);
    bt_test_feed(&s, request, sizeof(request));
    CHECK(packet(&s, out) == sizeof(unknown) && !memcmp(out, unknown, sizeof(unknown)));
    quiet(&s);
    /* Old profiles preserve their exact unsupported-command/default contract. */
    for (unsigned profile = 0; profile < BT_TEST_BLE_KEYBOARD; ++profile) {
        bt_test_reset(&s); CHECK(bt_test_set_profile(&s, profile));
        bt_test_feed(&s, supported, sizeof(supported));
        CHECK(packet(&s, out) == 71 && !(out[9] & 0x80));
        bt_test_feed(&s, request, sizeof(request));
        CHECK(packet(&s, out) == 7 && out[1] == 0x0e && out[6] == 1);
        quiet(&s);
    }
}

static void test_flow_enable_first(void)
{
    BtTest s; uint8_t out[259];
    bt_test_init(&s); CHECK(bt_test_set_profile(&s, BT_TEST_BLE_KEYBOARD));
    const uint8_t enable[] = {1,0x31,0x0c,1,1};
    bt_test_feed(&s, enable, sizeof(enable));
    CHECK(packet(&s, out) == 7 && out[1] == 0x0e && rd(out + 4) == 0x0c31);
    fprintf(stderr, "# flow-enable-first status=%u\n", out[6]);
    CHECK(out[6] == 0);
    CHECK(s.flow_control && !s.host_buffer_set && s.command_ready);
    const uint8_t buffers[] = {128,0,0,24,0,0,0};
    command(&s, 0x0c33, buffers, sizeof(buffers));
    CHECK(s.host_buffer_set && s.host_buffers == 24 && s.host_pending == 0);
    quiet(&s);
}

static void test_buffer_while_flow_enabled(void)
{
    BtTest s; uint8_t out[259];
    bt_test_init(&s); CHECK(bt_test_set_profile(&s, BT_TEST_BLE_KEYBOARD));
    const uint8_t buffers[] = {128,0,0,24,0,0,0}, enable = 1;
    command(&s, 0x0c33, buffers, sizeof(buffers));
    command(&s, 0x0c31, &enable, 1);
    const uint8_t update[] = {1,0x33,0x0c,7,64,0,0,3,0,0,0};
    bt_test_feed(&s, update, sizeof(update));
    CHECK(packet(&s, out) == 7 && out[1] == 0x0e && rd(out + 4) == 0x0c33);
    fprintf(stderr, "# buffer-flow-active status=%u\n", out[6]);
    CHECK(out[6] == 0);
    CHECK(s.flow_control && s.host_buffer_set && s.host_mtu == 64 && s.host_buffers == 3);
    quiet(&s);
}

static void test_flow_setup(void)
{
    BtTest s, other; uint8_t out[259], value[128];
    const uint8_t enable = 1, buffers[] = {128,0,0,1,0,0,0};
    const uint8_t mask[8] = {0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff};
    const uint8_t create[] = {1,0x0d,0x20,25,0x10,0,0x10,0,0,0,
        5,0,0,0,0,2,0,6,0,12,0,0,0,200,0,0,0,0,0};
    const uint8_t mtu[] = {2,23,0}, reply[] = {3,23,0};
    const uint8_t completed[] = {1,0x35,0x0c,5,1,1,0,1,0};

    test_flow_enable_first(); test_buffer_while_flow_enabled();
    bt_test_init(&s); CHECK(bt_test_set_profile(&s, BT_TEST_BLE_KEYBOARD));
    bt_test_init(&other); CHECK(bt_test_set_profile(&other, BT_TEST_BLE_KEYBOARD));
    command(&s, 0x0c31, &enable, 1);
    CHECK(!other.flow_control && !other.host_buffer_set);
    command(&s, 0x0c01, mask, sizeof(mask));
    bt_test_feed(&s, create, sizeof(create));
    CHECK(packet(&s, out) == 7 && out[1] == 0x0f && !out[3]);
    CHECK(packet(&s, out) == 22 && out[1] == 0x3e && !out[4]);
    CHECK(s.linked && s.flow_control && !s.host_buffer_set);

    /* Events/host-to-controller credits continue; ACL waits for buffer size. */
    hids_send(&s, mtu, sizeof(mtu)); quiet(&s);
    hids_send(&s, mtu, sizeof(mtu)); quiet(&s);
    CHECK(s.acl.count == 2 && s.host_pending == 0);
    command(&s, 0x0c33, buffers, sizeof(buffers));
    CHECK(receive(&s, value) == sizeof(reply) && !memcmp(value, reply, sizeof(reply)));
    CHECK(s.host_pending == 1 && s.acl.count == 1); quiet(&s);

    /* A rejected resize cannot erase an outstanding buffer or release data. */
    const uint8_t resize[] = {1,0x33,0x0c,7,64,0,0,3,0,0,0};
    const uint8_t rejected[] = {4,0x0e,4,1,0x33,0x0c,0x12};
    bt_test_feed(&s, resize, sizeof(resize));
    CHECK(packet(&s, out) == sizeof(rejected) && !memcmp(out, rejected, sizeof(rejected)));
    CHECK(s.host_mtu == 128 && s.host_buffers == 1 && s.host_pending == 1);
    quiet(&s);
    bt_test_feed(&s, completed, sizeof(completed));
    CHECK(s.command_ready && s.host_pending == 0);
    CHECK(receive(&s, value) == sizeof(reply) && !memcmp(value, reply, sizeof(reply)));
    CHECK(s.host_pending == 1); quiet(&s);
    bt_test_feed(&s, completed, sizeof(completed));
    CHECK(s.command_ready && s.host_pending == 0); quiet(&s);
    command(&s, 0x0c33, buffers, sizeof(buffers));

    command(&s, 0x0c03, NULL, 0);
    CHECK(!s.linked && !s.flow_control && !s.host_buffer_set && !s.host_pending && !s.acl.count);
    command(&s, 0x0c31, &enable, 1);
    CHECK(s.flow_control && !s.host_buffer_set); quiet(&s);
    CHECK(!other.flow_control && !other.host_buffer_set); quiet(&other);

    /* Preserve the four qualified profiles' existing admission boundaries. */
    for (unsigned profile = 0; profile < BT_TEST_BLE_KEYBOARD; ++profile) {
        bt_test_reset(&s); CHECK(bt_test_set_profile(&s, profile));
        const uint8_t first[] = {1,0x31,0x0c,1,1};
        const uint8_t denied[] = {4,0x0e,4,1,0x31,0x0c,0x12};
        bt_test_feed(&s, first, sizeof(first));
        CHECK(packet(&s, out) == sizeof(denied) && !memcmp(out, denied, sizeof(denied)));
        CHECK(!s.flow_control && !s.host_buffer_set); quiet(&s);
        command(&s, 0x0c33, buffers, sizeof(buffers));
        command(&s, 0x0c31, &enable, 1);
        bt_test_feed(&s, resize, sizeof(resize));
        CHECK(packet(&s, out) == sizeof(rejected) && !memcmp(out, rejected, sizeof(rejected)));
        CHECK(s.flow_control && s.host_mtu == 128 && s.host_buffers == 1);
        quiet(&s);
    }
}

int main(int argc, char **argv)
{
    if (argc == 2 && !strcmp(argv[1], "--case=find-filter")) { test_find_filter(); return 0; }
    if (argc == 2 && !strcmp(argv[1], "--case=auth-disconnect")) { test_auth_disconnect(); return 0; }
    if (argc == 2 && !strcmp(argv[1], "--case=remote-version")) { test_remote_version(); return 0; }
    if (argc == 2 && !strcmp(argv[1], "--case=flow-enable-first")) { test_flow_enable_first(); return 0; }
    if (argc == 2 && !strcmp(argv[1], "--case=buffer-flow-active")) { test_buffer_while_flow_enabled(); return 0; }
    CHECK(argc == 1);
    test_discovery(); puts("PASS discovery-security");
    test_map(); puts("PASS map-reference");
    test_input(); puts("PASS report-boot-suspend");
    test_output_errors(); puts("PASS output-att-errors");
    test_bounds_reset(); puts("PASS bounds-reset-isolation");
    test_find_filter(); puts("PASS find-type-value-filter");
    test_rand(); puts("PASS rand-provider-credit-reset");
    test_auth_disconnect(); puts("PASS auth-failure-auto-disconnect");
    test_remote_version(); puts("PASS remote-version-command");
    test_flow_setup(); puts("PASS flow-setup-credit-reset");
    printf("PASS HIDS groups=10 checks=%u context=%zu synthetic-wire-only\n", checks, sizeof(BtTest));
    return 0;
}

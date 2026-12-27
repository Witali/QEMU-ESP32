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
    fprintf(stderr, "HID failed line %d: %s\n", __LINE__, #c); exit(1); \
} } while (0)

static unsigned le16(const uint8_t *p) { return p[0] | ((unsigned)p[1] << 8); }
static unsigned be16(const uint8_t *p) { return ((unsigned)p[0] << 8) | p[1]; }
static void little(uint8_t *p, unsigned v) { p[0] = v; p[1] = v >> 8; }
static void big(uint8_t *p, unsigned v) { p[0] = v >> 8; p[1] = v; }

static unsigned packet(BtTest *s, uint8_t p[259])
{
    if (!bt_test_read(s, p, 1)) { return 0; }
    CHECK(p[0] == 2 || p[0] == 4);
    unsigned header = p[0] == 2 ? 5 : 3;
    for (unsigned i = 1; i < header; i++) { CHECK(bt_test_read(s, p + i, 1) == 1); }
    unsigned n = header + (p[0] == 2 ? le16(p + 3) : p[2]);
    CHECK(n <= 259);
    for (unsigned i = header; i < n; i++) { CHECK(bt_test_read(s, p + i, 1) == 1); }
    return n;
}

static void event(BtTest *s, unsigned code)
{
    uint8_t p[259];
    CHECK(packet(s, p) >= 3 && p[0] == 4 && p[1] == code);
    if (code == 3 || code == 6 || code == 8 || code == 0x36) { CHECK(p[3] == 0); }
}

static void command(BtTest *s, unsigned op, const uint8_t *p, unsigned n, bool async)
{
    uint8_t wire[259] = { 1, op, op >> 8, n }, out[259];
    if (n) { memcpy(wire + 4, p, n); }
    bt_test_feed(s, wire, n + 4);
    unsigned got = packet(s, out);
    CHECK(got >= 7 && out[0] == 4 && out[1] == (async ? 0x0f : 0x0e));
    CHECK(async ? out[3] == 0 && le16(out + 5) == op : out[6] == 0 && le16(out + 4) == op);
}

static void init(BtTest *s, BtTestProfile profile)
{
    const uint8_t mask[] = { 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff };
    const uint8_t one = 1;
    uint8_t create[13] = { 5, 0, 0, 0, 0, 2, 0x18, 0xcc, 1, 0, 0, 0, 1 };
    create[0] = profile == BT_TEST_KEYBOARD ? 1 : 5;
    bt_test_init(s);
    CHECK(bt_test_set_profile(s, profile));
    command(s, 0x0c03, NULL, 0, false);
    command(s, 0x0c01, mask, 8, false);
    command(s, 0x0c56, &one, 1, false);
    command(s, 0x0405, create, sizeof(create), true);
    event(s, 3);
}

static void secure(BtTest *s)
{
    const uint8_t handle[] = { 1, 0, 1 };
    const uint8_t io[] = { 5, 0, 0, 0, 0, 2, 1, 0, 3 };
    command(s, 0x0411, handle, 2, true);
    event(s, 0x31);
    command(s, 0x042b, io, sizeof(io), false);
    event(s, 0x33);
    command(s, 0x042c, io, 6, false);
    event(s, 0x36); event(s, 0x18); event(s, 6);
    command(s, 0x0413, handle, 3, true);
    event(s, 8);
    CHECK(s->authenticated && s->encrypted);
}

static void send_sdu(BtTest *s, unsigned cid, const uint8_t *p, unsigned n)
{
    uint8_t data[676], wire[133], out[259];
    CHECK(n <= 672);
    little(data, n); little(data + 2, cid);
    memcpy(data + 4, p, n);
    for (unsigned at = 0; at < n + 4;) {
        unsigned chunk = n + 4 - at;
        if (chunk > 128) { chunk = 128; }
        wire[0] = 2; little(wire + 1, at ? 0x1001 : 0x2001);
        little(wire + 3, chunk); memcpy(wire + 5, data + at, chunk);
        bt_test_feed(s, wire, chunk + 5);
        CHECK(packet(s, out) == 8 && out[1] == 0x13 && le16(out + 6) == 1);
        at += chunk;
    }
}

static unsigned read_sdu(BtTest *s, unsigned cid, uint8_t out[1024])
{
    uint8_t wire[259], assembled[676];
    unsigned used = 0, wanted = 4;
    do {
        unsigned n = packet(s, wire);
        CHECK(n >= 6 && wire[0] == 2 && le16(wire + 1) == (used ? 0x1001 : 0x2001));
        CHECK(le16(wire + 3) == n - 5 && n - 5 <= 128 && used + n - 5 <= sizeof(assembled));
        memcpy(assembled + used, wire + 5, n - 5);
        used += n - 5;
        if (used >= 4) { wanted = le16(assembled) + 4; }
    } while (used < wanted);
    CHECK(used == wanted && le16(assembled + 2) == cid);
    memcpy(out, assembled + 4, used - 4);
    return used - 4;
}

static void channel(BtTest *s, unsigned index, unsigned mtu, unsigned result)
{
    uint8_t request[] = { 2, 0x22, 4, 0, index == 2 ? 1 : index ? 0x13 : 0x11,
                          0, 0x80 + index, 0 };
    uint8_t out[1024];
    send_sdu(s, 1, request, sizeof(request));
    CHECK(read_sdu(s, 1, out) == 12 && out[0] == 3 && out[1] == 0x22);
    CHECK(le16(out + 8) == result && le16(out + 4) == (result ? 0 : 0x40 + index));
    if (result) { return; }
    CHECK(read_sdu(s, 1, out) == 12 && out[0] == 4 && le16(out + 10) == 128);
    unsigned id = out[1];
    uint8_t config[] = { 4, 0x23, 8, 0, 0x40 + index, 0, 0, 0, 1, 2, mtu, mtu >> 8 };
    uint8_t response[] = { 5, id, 6, 0, 0x40 + index, 0, 0, 0, 0, 0 };
    send_sdu(s, 1, config, sizeof(config));
    CHECK(read_sdu(s, 1, out) == 10 && out[0] == 5 && le16(out + 8) == 0);
    send_sdu(s, 1, response, sizeof(response));
    CHECK(s->channel[index].configured_in && s->channel[index].configured_out);
}

static const uint8_t all_hid[] = { 6, 0x12, 0x34, 0, 15,
    0x35, 3, 0x19, 0x11, 0x24, 0xff, 0xff, 0x35, 5, 0x0a, 0, 0, 0xff, 0xff, 0 };

/* Independent response element walker; all bounds checked before advancing. */
static unsigned de(const uint8_t *p, unsigned n, unsigned *header)
{
    CHECK(n >= 1);
    unsigned size = p[0] & 7, length;
    *header = size < 5 ? 1 : size == 5 ? 2 : 3;
    CHECK(size <= 6 && n >= *header);
    length = size < 5 ? 1u << size : size == 5 ? p[1] : be16(p + 1);
    CHECK(length <= n - *header);
    return length + *header;
}

static void inspect_record(const uint8_t *p, unsigned n)
{
    unsigned h, total = de(p, n, &h), seen = 0, last = 0;
    CHECK(total == n && p[0] >> 3 == 6);
    for (unsigned at = h; at < n;) {
        CHECK(n - at >= 3 && p[at] == 9);
        unsigned id = be16(p + at + 1), header;
        at += 3;
        unsigned length = de(p + at, n - at, &header);
        CHECK(!seen || id > last);
        if (id == 4) {
            const uint8_t expected[] = { 0x35, 13, 0x35, 6, 0x19, 1, 0, 9, 0, 0x11,
                                         0x35, 3, 0x19, 0, 0x11 };
            CHECK(length == sizeof(expected) && !memcmp(p + at, expected, length));
        } else if (id == 0x206) {
            const uint8_t *v = p + at;
            CHECK(v[0] == 0x35 && v[2] == 0x35 && v[4] == 8 && v[5] == 0x22);
            CHECK(v[6] == 0x25 && v[7] + 8u == length && v[7] > 50);
            CHECK(v[8] == 5 && v[9] == 1 && v[10] == 9 && v[11] == 6);
            CHECK(v[14] == 0x85 && v[15] == 1 && v[length - 1] == 0xc0);
        } else if (id == 0x20e) {
            CHECK(length == 2 && p[at] == 0x28 && p[at + 1] == 1);
        }
        seen++;
        last = id;
        at += length;
    }
    CHECK(seen == 19);
}

static void test_sdp(void)
{
    BtTest s;
    uint8_t query[40], out[1024], full[1024], saved[5];
    unsigned used = 0, token = 0, pages = 0;
    init(&s, BT_TEST_CLASSIC_HID);
    CHECK(!s.encrypted);
    channel(&s, 0, 128, 3); /* HID requires security; SDP remains public. */
    channel(&s, 2, 48, 0);
    const uint8_t search[] = { 2, 0x12, 0x34, 0, 8, 0x35, 3, 0x19, 0x11, 0x24, 0, 1, 0 };
    const uint8_t found[] = { 3, 0x12, 0x34, 0, 9, 0, 1, 0, 1, 0, 1, 0, 1, 0 };
    send_sdu(&s, 0x42, search, sizeof(search));
    CHECK(read_sdu(&s, 0x82, out) == sizeof(found) && !memcmp(out, found, sizeof(found)));
    memcpy(query, all_hid, sizeof(all_hid));
    do {
        unsigned n = sizeof(all_hid) + token;
        big(query + 3, n - 5);
        send_sdu(&s, 0x42, query, n);
        n = read_sdu(&s, 0x82, out);
        CHECK(n <= 48 && out[0] == 7 && out[1] == query[1] && out[2] == query[2]);
        unsigned part = be16(out + 5);
        CHECK(be16(out + 3) == n - 5 && part && part + used <= sizeof(full));
        memcpy(full + used, out + 7, part);
        used += part;
        token = out[7 + part];
        CHECK(token == 0 || token == 4);
        CHECK(n == part + 8 + token);
        memcpy(query + 19, out + 7 + part, token + 1);
        if (!pages) { memcpy(saved, query + 19, 5); }
        query[2]++;
        CHECK(++pages < 32);
    } while (token);
    unsigned outer_header, record_header;
    CHECK(de(full, used, &outer_header) == used && full[0] >> 3 == 6);
    CHECK(de(full + outer_header, used - outer_header, &record_header) == used - outer_header);
    inspect_record(full + outer_header, used - outer_header);
    CHECK(pages > 2);
    memcpy(query, all_hid, sizeof(all_hid));
    memcpy(query + 19, saved, 5);
    big(query + 3, 19);
    send_sdu(&s, 0x42, query, 24); /* Completed/stale continuation cannot resume. */
    CHECK(read_sdu(&s, 0x82, out) == 7 && out[0] == 1 && be16(out + 5) == 5);
    CHECK(bt_test_disconnect(&s)); event(&s, 5);
    CHECK(!s.sdp.active && !s.sdp.response_length && !s.channel[2].peer);
    init(&s, BT_TEST_KEYBOARD);
    channel(&s, 2, 128, 2); /* Existing Boot fixture gains no SDP endpoint. */
}

static void test_sdp_errors(void)
{
    BtTest s;
    uint8_t query[128], out[1024];
    init(&s, BT_TEST_CLASSIC_HID);
    channel(&s, 2, 128, 0);
    for (unsigned n = 3; n < sizeof(all_hid); n++) {
        memcpy(query, all_hid, sizeof(all_hid));
        if (n >= 5) { big(query + 3, n - 5); }
        send_sdu(&s, 0x42, query, n);
        CHECK(read_sdu(&s, 0x82, out) == 7 && out[0] == 1);
        CHECK(be16(out + 5) >= 3 && be16(out + 5) <= 5);
        CHECK(!s.fault);
    }
    memcpy(query, all_hid, sizeof(all_hid));
    query[5] = 0x37; memset(query + 6, 0xff, 4); /* Huge declared sequence. */
    send_sdu(&s, 0x42, query, sizeof(all_hid));
    CHECK(read_sdu(&s, 0x82, out) == 7 && be16(out + 5) == 3);
    const uint8_t invalid_handle[] = { 4, 1, 2, 0, 14, 0, 9, 0, 1,
        0, 7, 0x35, 5, 0x0a, 0, 0, 0xff, 0xff, 0 };
    send_sdu(&s, 0x42, invalid_handle, sizeof(invalid_handle));
    CHECK(read_sdu(&s, 0x82, out) == 7 && be16(out + 5) == 2);
}

static void test_report(void)
{
    BtTest s;
    uint8_t out[1024];
    const uint8_t usages[6] = { 4 };
    const uint8_t expected[] = { 0xa1, 1, 2, 0, 4, 0, 0, 0, 0, 0 };
    const uint8_t get[] = { 0x41, 1 }, set_leds[] = { 0x52, 1, 3 };
    init(&s, BT_TEST_CLASSIC_HID);
    CHECK(!bt_test_keys(&s, 2, usages));
    secure(&s); channel(&s, 0, 128, 0); channel(&s, 1, 128, 0);
    CHECK(!s.boot && bt_test_keys(&s, 2, usages));
    CHECK(read_sdu(&s, 0x81, out) == sizeof(expected) && !memcmp(out, expected, sizeof(expected)));
    send_sdu(&s, 0x40, get, sizeof(get));
    CHECK(read_sdu(&s, 0x80, out) == sizeof(expected) && !memcmp(out, expected, sizeof(expected)));
    send_sdu(&s, 0x40, set_leds, sizeof(set_leds));
    CHECK(read_sdu(&s, 0x80, out) == 1 && out[0] == 0 && s.leds == 3);
    CHECK(bt_test_disconnect(&s)); event(&s, 5);
    CHECK(!s.leds && !s.keyboard[0] && !s.keyboard[2]);
}

static void test_boot_declaration(void)
{
    BtTest s;
    uint8_t out[1024];
    const uint8_t request[] = { 4, 1, 2, 0, 18, 0, 1, 0, 1,
        0xff, 0xff, 0x35, 9, 9, 2, 4, 9, 2, 5, 9, 2, 0x0e, 0 };
    bool cable = false, reconnect = false, boot = false;
    unsigned seen = 0, header;
    init(&s, BT_TEST_CLASSIC_HID); channel(&s, 2, 128, 0);
    send_sdu(&s, 0x42, request, sizeof(request));
    unsigned n = read_sdu(&s, 0x82, out);
    CHECK(n >= 8 && out[0] == 5 && be16(out + 5) == n - 8 && out[n - 1] == 0);
    const uint8_t *p = out + 7;
    n -= 8;
    CHECK(de(p, n, &header) == n);
    for (unsigned at = header; at < n; at += 5) {
        CHECK(n - at >= 5 && p[at] == 9 && p[at + 3] == 0x28 && p[at + 4] <= 1);
        unsigned id = be16(p + at + 1);
        if (id == 0x204) { cable = p[at + 4]; seen |= 1; }
        else if (id == 0x205) { reconnect = p[at + 4]; seen |= 2; }
        else if (id == 0x20e) { boot = p[at + 4]; seen |= 4; }
        else { CHECK(false); }
    }
    CHECK(seen == 7);
    fprintf(stderr, "# boot-declaration boot=%u cable=%u reconnect=%u\n", boot, cable, reconnect);
    CHECK(!boot || (cable && reconnect)); /* HID1.1.2 section5.3.4.12. */
}

static void test_no_boot(void)
{
    BtTest s;
    uint8_t out[1024];
    const uint8_t boot = 0x70;
    init(&s, BT_TEST_CLASSIC_HID); secure(&s); channel(&s, 0, 128, 0);
    send_sdu(&s, 0x40, &boot, 1);
    CHECK(read_sdu(&s, 0x80, out) == 1);
    fprintf(stderr, "# report-only-boot status=%u\n", out[0]);
    CHECK(out[0] == 3 && !s.boot);
}

int main(int argc, char **argv)
{
    if (argc == 2 && !strcmp(argv[1], "--case=boot-declaration")) {
        test_boot_declaration(); return 0;
    }
    if (argc == 2 && !strcmp(argv[1], "--case=report-only-boot")) {
        test_no_boot(); return 0;
    }
    CHECK(argc == 1);
    test_sdp(); puts("PASS sdp-continuation");
    test_sdp_errors(); puts("PASS sdp-errors");
    test_report(); puts("PASS classic-report");
    printf("PASS hid groups=3 checks=%u context=%zu\n", checks, sizeof(BtTest));
    return 0;
}

/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Reuse transport-only test helpers; all legacy tests keep their own entry. */
int bt_hids_legacy_test_entry(int argc, char **argv);
#define main bt_hids_legacy_test_entry
#include "test-bt-hids.c"
#undef main

static void controls_init(BtTest *s, bool secure)
{
    const uint8_t mask[8] = {255,255,255,255,255,255,255,255};
    const uint8_t create[] = {1,0x0d,0x20,25,0x10,0,0x10,0,0,0,
        6,0,0,0,0,2,0,6,0,12,0,0,0,200,0,0,0,0,0};
    uint8_t out[259];
    bt_test_init(s);
    CHECK(bt_test_set_profile(s, BT_TEST_BLE_CONTROLS));
    command(s, 0x0c03, NULL, 0);
    command(s, 0x0c01, mask, 8);
    bt_test_feed(s, create, sizeof(create));
    CHECK(packet(s, out) == 7 && out[1] == 0x0f && !out[3]);
    CHECK(packet(s, out) == 22 && out[1] == 0x3e && !out[4]);
    CHECK(s->linked);
    if (secure) { encrypt(s, true, 0); }
}

static void controls_write(BtTest *s, unsigned handle, unsigned value)
{
    const uint8_t request[] = {0x12, handle, handle >> 8, value, value >> 8};
    const uint8_t reply = 0x13;
    expect(s, request, sizeof(request), &reply, 1);
}

static unsigned controls_map(BtTest *s, uint8_t map[256])
{
    unsigned used = 0;
    for (;;) {
        uint8_t p[128];
        const uint8_t request[] = {0x0c, 21, 0, used, used >> 8};
        CHECK(used < 256);
        hids_send(s, request, sizeof(request));
        unsigned n = receive(s, p);
        CHECK(n >= 1 && n <= 23 && p[0] == 0x0d);
        CHECK(n - 1 <= 256 - used);
        memcpy(map + used, p + 1, n - 1);
        used += n - 1;
        if (n < 23) { return used; }
    }
}

static void test_controls_map(void)
{
    BtTest s, old;
    uint8_t map[256], baseline[256];
    controls_init(&s, false);
    const uint8_t read[] = {0x0a,21,0};
    const uint8_t denied[] = {1,0x0a,21,0,0x0f};
    expect(&s, read, sizeof(read), denied, sizeof(denied));
    encrypt(&s, true, 0);
    unsigned length = controls_map(&s, map);
    CHECK(length > 80 && length < sizeof(map));
    init(&old, true);
    unsigned base_length = controls_map(&old, baseline);
    CHECK(base_length == 66 && !memcmp(map, baseline, base_length));

    /* Independent HID short-item decoder: lengths/pages come from the wire. */
    unsigned page = 0, id = 0, size = 0, count = 0;
    unsigned bits[4][2] = {{0}}, pages[4] = {0};
    for (unsigned at = 0; at < length;) {
        unsigned prefix = map[at++], n = prefix & 3;
        CHECK(prefix != 0xfe);
        if (n == 3) { n = 4; }
        CHECK(n <= length - at);
        unsigned value = 0;
        for (unsigned i = 0; i < n; i++) { value |= (unsigned)map[at++] << (8 * i); }
        switch (prefix & 0xfc) {
        case 0x04: page = value; break;
        case 0x84: id = value; CHECK(id >= 1 && id <= 3); break;
        case 0x74: size = value; break;
        case 0x94: count = value; break;
        case 0x80: case 0x90:
            CHECK(id >= 1 && id <= 3 && size <= 32 && count <= 8);
            bits[id][(prefix & 0xfc) == 0x90] += size * count;
            if (!(value & 1)) { pages[id] = page; }
            break;
        default: break;
        }
    }
    CHECK(bits[1][0] == 64 && bits[1][1] == 8 && pages[1] == 7);
    CHECK(bits[2][0] == 16 && !bits[2][1] && pages[2] == 12);
    CHECK(bits[3][0] == 8 && !bits[3][1] && pages[3] == 1);
    const uint8_t refs[][5] = {{0x0a,27,0,1,1},{0x0a,30,0,1,2},
                              {0x0a,34,0,2,1},{0x0a,38,0,3,1}};
    for (unsigned i = 0; i < 4; i++) {
        uint8_t reply[] = {0x0b, refs[i][3], refs[i][4]};
        expect(&s, refs[i], 3, reply, sizeof(reply));
    }
    const unsigned absent[] = {0x2a4e,0x2a22,0x2a32};
    for (unsigned i = 0; i < 3; i++) {
        const uint8_t request[] = {8,1,0,255,255,absent[i],absent[i] >> 8};
        const uint8_t reply[] = {1,8,1,0,0x0a};
        expect(&s, request, sizeof(request), reply, sizeof(reply));
    }
    const uint8_t offset[] = {0x0c,21,0,length + 1,(length + 1) >> 8};
    const uint8_t invalid[] = {1,0x0c,21,0,7};
    expect(&s, offset, sizeof(offset), invalid, sizeof(invalid));
    quiet(&s);
}

static void test_controls_reports(void)
{
    BtTest s;
    uint8_t out[128];
    const unsigned selectors[] = {0xe9,0xea,0xe2,0xb6,0xb5,0xb7,0xb0,0xcd,
                                  0x221,0x223,0x196,0x18a};
    controls_init(&s, true);
    CHECK(!bt_test_consumer(&s, 0xe9) && !bt_test_system(&s, 1));
    controls_write(&s, 33, 1);
    CHECK(!bt_test_system(&s, 1));
    for (unsigned i = 0; i < sizeof(selectors) / sizeof(selectors[0]); i++) {
        unsigned v = selectors[i];
        CHECK(bt_test_consumer(&s, v));
        const uint8_t press[] = {0x1b,32,0,v,v >> 8};
        CHECK(receive(&s, out) == sizeof(press) && !memcmp(out, press, sizeof(press)));
        CHECK(s.le.consumer == v);
        CHECK(bt_test_consumer(&s, 0));
        const uint8_t release[] = {0x1b,32,0,0,0};
        CHECK(receive(&s, out) == sizeof(release) && !memcmp(out, release, sizeof(release)));
    }
    controls_write(&s, 37, 1);
    for (unsigned mask = 1; mask <= 7; mask++) {
        CHECK(bt_test_system(&s, mask));
        const uint8_t press[] = {0x1b,36,0,mask};
        CHECK(receive(&s, out) == sizeof(press) && !memcmp(out, press, sizeof(press)));
        CHECK(bt_test_system(&s, 0));
        const uint8_t release[] = {0x1b,36,0,0};
        CHECK(receive(&s, out) == sizeof(release) && !memcmp(out, release, sizeof(release)));
    }
    controls_write(&s, 26, 1);
    const uint8_t keys[6] = {4,0,0,0,0,0};
    CHECK(bt_test_keys(&s, 2, keys));
    const uint8_t keyboard[] = {0x1b,25,0,2,0,4,0,0,0,0,0};
    CHECK(receive(&s, out) == sizeof(keyboard) && !memcmp(out, keyboard, sizeof(keyboard)));
    CHECK(!bt_test_consumer(&s, 0x400) && !bt_test_system(&s, 8));
    s.authenticated = false;
    CHECK(!bt_test_consumer(&s, 0xe9) && !bt_test_system(&s, 1));
    s.authenticated = true;
    const uint8_t suspend[] = {0x52,23,0,0};
    hids_send(&s, suspend, sizeof(suspend)); quiet(&s);
    uint64_t reports = s.reports;
    CHECK(!bt_test_consumer(&s, 0xe9) && !bt_test_system(&s, 1));
    CHECK(s.reports == reports);
    const uint8_t resume[] = {0x52,23,0,1};
    hids_send(&s, resume, sizeof(resume)); quiet(&s);
    controls_write(&s, 33, 0);
    CHECK(!bt_test_consumer(&s, 0xe9) && bt_test_system(&s, 1));
    CHECK(receive(&s, out) == 4 && out[1] == 36);
}

static void test_controls_queue_reset(void)
{
    BtTest s, other;
    uint8_t out[128];
    controls_init(&s, true); controls_write(&s, 33, 1);
    for (unsigned i = 1; i <= BT_TEST_QUEUE; i++) { CHECK(bt_test_consumer(&s, i)); }
    uint64_t reports = s.reports;
    CHECK(!bt_test_consumer(&s, 0xe9));
    CHECK(s.reports == reports && s.le.consumer == BT_TEST_QUEUE && !s.fault);
    for (unsigned i = 1; i <= BT_TEST_QUEUE; i++) {
        CHECK(receive(&s, out) == 5 && out[1] == 32 && out[3] == i && !out[4]);
    }
    CHECK(bt_test_consumer(&s, 0)); CHECK(receive(&s, out) == 5);
    CHECK(bt_test_disconnect(&s));
    uint8_t event[259]; CHECK(packet(&s, event) == 7 && event[1] == 5);
    CHECK(!s.le.consumer && !s.le.system && !s.le.controls_cccd[0] &&
          !s.le.controls_cccd[1] && !s.le.controls_cccd[2]);
    CHECK(!bt_test_consumer(&s, 1)); quiet(&s);
    bt_test_reset(&s);
    CHECK(s.profile == BT_TEST_BLE_CONTROLS && !s.le.consumer && !s.le.system);
    for (unsigned profile = 0; profile < BT_TEST_BLE_CONTROLS; profile++) {
        bt_test_init(&other); CHECK(bt_test_set_profile(&other, profile));
        other.linked = other.encrypted = other.authenticated = true;
        other.le.controls_cccd[1] = other.le.controls_cccd[2] = 1;
        CHECK(!bt_test_consumer(&other, 1) && !bt_test_system(&other, 1));
        quiet(&other);
    }
}

int main(int argc, char **argv)
{
    (void)argv;
    CHECK(argc == 1);
    test_controls_map(); puts("PASS controls-map-reference-blob-no-boot");
    test_controls_reports(); puts("PASS consumer-system-keyboard-subscription-security");
    test_controls_queue_reset(); puts("PASS controls-atomic-queue-reset-old-profile-isolation");
    printf("PASS controls groups=3 checks=%u context=%zu synthetic-wire-only\n", checks, sizeof(BtTest));
    return 0;
}

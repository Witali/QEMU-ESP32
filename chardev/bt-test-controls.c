/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Opt-in Report-only generic HID controls. No SMP, radio or cipher. */
#ifndef BT_TEST_STANDALONE
#include "qemu/osdep.h"
#endif
#include "chardev/bt-test-internal.h"
#include <string.h>

static unsigned rd(const uint8_t *p) { return p[0] | ((unsigned)p[1] << 8); }
static void wr(uint8_t *p, unsigned v) { p[0] = v; p[1] = v >> 8; }

/* ID1 keeps the old keyboard fields. ID2 is a single Consumer-page selector;
 * ID3 has System Power Down/Sleep/Wake Up bits. IDs are GATT metadata only. */
static const uint8_t report_map[] = {
    0x05,1, 0x09,6, 0xa1,1, 0x85,1, 0x05,7, 0x19,0xe0, 0x29,0xe7,
    0x15,0, 0x25,1, 0x75,1, 0x95,8, 0x81,2,
    0x75,8, 0x95,1, 0x81,1,
    0x05,8, 0x19,1, 0x29,5, 0x75,1, 0x95,5, 0x91,2,
    0x75,3, 0x95,1, 0x91,1,
    0x05,7, 0x19,0, 0x29,0xdf, 0x15,0, 0x26,0xdf,0,
    0x75,8, 0x95,6, 0x81,0, 0xc0,
    0x05,0x0c, 0x09,1, 0xa1,1, 0x85,2,
    0x15,0, 0x26,0xff,3, 0x19,0, 0x2a,0xff,3,
    0x75,16, 0x95,1, 0x81,0, 0xc0,
    0x05,1, 0x09,0x80, 0xa1,1, 0x85,3,
    0x15,0, 0x25,1, 0x19,0x81, 0x29,0x83,
    0x75,1, 0x95,3, 0x81,2,
    0x75,5, 0x95,1, 0x81,1, 0xc0,
};

bool bt_test_controls_attribute(const BtTest *s, unsigned h, BtTestHidAttribute *a)
{
    static const struct { uint8_t handle, properties; uint16_t uuid; } chars[] = {
        {2,2,0x2a00}, {4,2,0x2a01}, {7,2,0x2b3a}, {10,0x12,0x2a19},
        {14,2,0x2a50}, {18,2,0x2a4a}, {20,2,0x2a4b}, {22,4,0x2a4c},
        {24,0x12,0x2a4d}, {28,0x0e,0x2a4d},
        {31,0x12,0x2a4d}, {35,0x12,0x2a4d},
    };
    memset(a, 0, sizeof(*a));
    a->end = h;
    a->readable = true;
    a->encrypted = h >= 9;
    if (!h || h > BT_TEST_CONTROLS_LAST_HANDLE) { return false; }
    for (unsigned i = 0; i < sizeof(chars) / sizeof(chars[0]); i++) {
        if (h == chars[i].handle) {
            a->uuid = 0x2803; a->length = 5; a->encrypted = false;
            a->value[0] = chars[i].properties;
            wr(a->value + 1, h + 1); wr(a->value + 3, chars[i].uuid);
            return true;
        }
    }
    switch (h) {
    case 1: case 6: case 9: case 13: case 16:
        a->uuid = 0x2800; a->length = 2; a->encrypted = false;
        wr(a->value, h == 1 ? 0x1800 : h == 6 ? 0x1801 : h == 9 ? 0x180f :
                     h == 13 ? 0x180a : 0x1812);
        a->end = h == 1 ? 5 : h == 6 ? 8 : h == 9 ? 12 : h == 13 ? 15 : 38;
        break;
    case 3: {
        const char *name = bt_test_profile_info(s->profile)->device_name;
        a->uuid = 0x2a00; a->length = strlen(name);
        memcpy(a->value, name, a->length); break;
    }
    case 5: a->uuid = 0x2a01; a->length = 2; wr(a->value, 0x03c0); break;
    case 8: a->uuid = 0x2b3a; a->length = 1; break;
    case 11: a->uuid = 0x2a19; a->length = 1; a->value[0] = s->le.battery; break;
    case 12: case 26: case 33: case 37:
        a->uuid = 0x2902; a->length = 2;
        wr(a->value, h == 12 ? s->le.cccd :
           s->le.controls_cccd[h == 26 ? 0 : h == 33 ? 1 : 2]); break;
    case 15: {
        const uint8_t pnp[] = {1, 0xff, 0xff, 1, 0, 1, 0};
        a->uuid = 0x2a50; a->length = sizeof(pnp);
        memcpy(a->value, pnp, sizeof(pnp)); break;
    }
    case 17:
        a->uuid = 0x2802; a->length = 6; a->encrypted = false;
        wr(a->value, 9); wr(a->value + 2, 12); wr(a->value + 4, 0x180f); break;
    case 19: a->uuid = 0x2a4a; a->length = 4; wr(a->value, 0x111); break;
    case 21:
        a->uuid = 0x2a4b; a->length = sizeof(report_map);
        a->long_value = report_map; break;
    case 23: a->uuid = 0x2a4c; a->readable = false; a->length = 1; break;
    case 25:
        a->uuid = 0x2a4d; a->length = 8;
        memcpy(a->value, s->keyboard, 8); break;
    case 27: case 30: case 34: case 38:
        a->uuid = 0x2908; a->length = 2;
        a->value[0] = h == 34 ? 2 : h == 38 ? 3 : 1;
        a->value[1] = h == 30 ? 2 : 1; break;
    case 29:
        a->uuid = 0x2a4d; a->length = 1; a->value[0] = s->le.leds; break;
    case 32:
        a->uuid = 0x2a4d; a->length = 2; wr(a->value, s->le.consumer); break;
    case 36:
        a->uuid = 0x2a4d; a->length = 1; a->value[0] = s->le.system; break;
    default: return false;
    }
    return true;
}

unsigned bt_test_controls_write(BtTest *s, unsigned h, const uint8_t *p,
                                unsigned n, bool response)
{
    if (!h || h > BT_TEST_CONTROLS_LAST_HANDLE) { return 1; }
    bool cccd = h == 12 || h == 26 || h == 33 || h == 37;
    if (!cccd && h != 23 && h != 29) { return 3; }
    if (response && h == 23) { return 3; }
    if (!s->encrypted) { return 0x0f; }
    if (!s->authenticated) { return 5; }
    if (n != (cccd ? 2u : 1u)) { return 0x0d; }
    if ((cccd && rd(p) > 1) || (!cccd && p[0] > (h == 29 ? 31 : 1))) { return 0x13; }
    if (response && s->acl.count == BT_TEST_QUEUE) { return 0x11; }
    if (h == 12) { s->le.cccd = rd(p); }
    else if (cccd) { s->le.controls_cccd[h == 26 ? 0 : h == 33 ? 1 : 2] = rd(p); }
    else if (h == 23) { s->le.suspended = p[0] == 0; }
    else { s->le.leds = p[0]; }
    if (response) { const uint8_t reply = 0x13; bt_test_sdu(s, 4, &reply, 1); }
    return 0;
}

static bool notify(BtTest *s, unsigned slot, const uint8_t *value, unsigned length)
{
    static const uint8_t handles[] = {25, 32, 36};
    uint8_t p[11] = {0x1b, 0, 0};
    if (slot >= sizeof(handles) || length > sizeof(p) - 3 ||
        s->profile != BT_TEST_BLE_CONTROLS || s->fault || !s->linked ||
        !s->encrypted || !s->authenticated || s->le.suspended ||
        !s->le.controls_cccd[slot] || s->acl.count == BT_TEST_QUEUE) { return false; }
    p[1] = handles[slot];
    memcpy(p + 3, value, length);
    bt_test_sdu(s, 4, p, length + 3);
    if (s->fault) { return false; }
    s->reports++;
    return true;
}

bool bt_test_controls_keys(BtTest *s, uint8_t modifiers, const uint8_t usages[6])
{
    uint8_t value[8] = {modifiers, 0};
    if (!usages) { return false; }
    for (unsigned i = 0; i < 6; i++) {
        if (usages[i] && (usages[i] < 4 || usages[i] >= 224)) { return false; }
        for (unsigned j = 0; usages[i] && j < i; j++) {
            if (usages[j] == usages[i]) { return false; }
        }
    }
    memcpy(value + 2, usages, 6);
    if (!notify(s, 0, value, sizeof(value))) { return false; }
    memcpy(s->keyboard, value, sizeof(value));
    return true;
}

bool bt_test_consumer(BtTest *s, unsigned selector)
{
    uint8_t value[2];
    if (selector > 0x03ff) { return false; }
    wr(value, selector);
    if (!notify(s, 1, value, sizeof(value))) { return false; }
    s->le.consumer = selector;
    return true;
}

bool bt_test_system(BtTest *s, unsigned mask)
{
    uint8_t value = mask;
    if (mask > 7 || !notify(s, 2, &value, 1)) { return false; }
    s->le.system = mask;
    return true;
}

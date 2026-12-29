/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Fixed diagnostic HIDS1.0/ATT server. No SMP, radio or cryptography. */
#ifndef BT_TEST_STANDALONE
#include "qemu/osdep.h"
#endif
#include "chardev/bt-test-internal.h"
#include <string.h>

static unsigned rd(const uint8_t *p) { return p[0] | ((unsigned)p[1] << 8); }
static void wr(uint8_t *p, unsigned v) { p[0] = v; p[1] = v >> 8; }

/* ID1 keyboard: modifier8, reserved8, six usages; output five LEDs + padding.
 * Report ID is conveyed by Report Reference, not in the GATT value. */
static const uint8_t report_map[] = {
    0x05,1, 0x09,6, 0xa1,1, 0x85,1, 0x05,7, 0x19,0xe0, 0x29,0xe7,
    0x15,0, 0x25,1, 0x75,1, 0x95,8, 0x81,2,
    0x75,8, 0x95,1, 0x81,1,
    0x05,8, 0x19,1, 0x29,5, 0x75,1, 0x95,5, 0x91,2,
    0x75,3, 0x95,1, 0x91,1,
    0x05,7, 0x19,0, 0x29,0xdf, 0x15,0, 0x26,0xdf,0,
    0x75,8, 0x95,6, 0x81,0, 0xc0,
};

typedef BtTestHidAttribute Attribute;

static const uint8_t *attribute_value(const Attribute *a)
{
    return a->long_value ? a->long_value : a->value;
}

static bool attribute(const BtTest *s, unsigned h, Attribute *a)
{
    static const struct { uint8_t h, properties; uint16_t uuid; } chars[] = {
        {2,2,0x2a00}, {4,2,0x2a01}, {7,2,0x2b3a}, {10,0x12,0x2a19},
        {14,2,0x2a50}, {18,2,0x2a4a}, {20,2,0x2a4b}, {22,4,0x2a4c},
        {24,6,0x2a4e}, {26,0x12,0x2a4d}, {30,0x0e,0x2a4d},
        {33,0x12,0x2a22}, {36,0x0e,0x2a32},
    };
    if (s->profile == BT_TEST_BLE_CONTROLS) {
        return bt_test_controls_attribute(s, h, a);
    }
    memset(a, 0, sizeof(*a));
    a->end = h; a->readable = true; a->encrypted = h >= 9;
    if (!h || h > 37) { return false; }
    for (unsigned i = 0; i < sizeof(chars) / sizeof(chars[0]); i++) {
        if (h == chars[i].h) {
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
        a->end = h == 1 ? 5 : h == 6 ? 8 : h == 9 ? 12 : h == 13 ? 15 : 37;
        break;
    case 3: {
        const char *name = bt_test_profile_info(s->profile)->device_name;
        a->uuid = 0x2a00; a->length = strlen(name);
        memcpy(a->value, name, a->length); break;
    }
    case 5: a->uuid = 0x2a01; a->length = 2; wr(a->value, 0x03c1); break;
    case 8: a->uuid = 0x2b3a; a->length = 1; break;
    case 11: a->uuid = 0x2a19; a->length = 1; a->value[0] = s->le.battery; break;
    case 12: case 28: case 35:
        a->uuid = 0x2902; a->length = 2;
        wr(a->value, h == 12 ? s->le.cccd : s->le.hid_cccd[h == 35]); break;
    case 15: {
        const uint8_t pnp[] = { 1, 0xff, 0xff, 1, 0, 1, 0 };
        a->uuid = 0x2a50; a->length = sizeof(pnp);
        memcpy(a->value, pnp, sizeof(pnp)); break;
    }
    case 17:
        a->uuid = 0x2802; a->encrypted = false; a->length = 6;
        wr(a->value, 9); wr(a->value + 2, 12); wr(a->value + 4, 0x180f); break;
    case 19:
        a->uuid = 0x2a4a; a->length = 4; wr(a->value, 0x111); break;
    case 21:
        a->uuid = 0x2a4b; a->length = sizeof(report_map);
        memcpy(a->value, report_map, sizeof(report_map)); break;
    case 23: a->uuid = 0x2a4c; a->readable = false; a->length = 1; break;
    case 25: a->uuid = 0x2a4e; a->length = 1; a->value[0] = s->le.protocol; break;
    case 27: case 34:
        a->uuid = h == 27 ? 0x2a4d : 0x2a22; a->length = 8;
        memcpy(a->value, s->keyboard, 8); break;
    case 29: case 32:
        a->uuid = 0x2908; a->length = 2;
        a->value[0] = 1; a->value[1] = h == 29 ? 1 : 2; break;
    case 31: case 37:
        a->uuid = h == 31 ? 0x2a4d : 0x2a32;
        a->length = 1; a->value[0] = s->le.leds; break;
    default: return false;
    }
    return true;
}

static unsigned readable(const BtTest *s, const Attribute *a)
{
    return !a->readable ? 2 : a->encrypted && !s->encrypted ? 0x0f :
           a->encrypted && !s->authenticated ? 5 : 0;
}

static void hids_error(BtTest *s, unsigned op, unsigned handle, unsigned reason)
{
    const uint8_t p[] = { 1, op, handle, handle >> 8, reason };
    bt_test_sdu(s, 4, p, sizeof(p));
}

static bool uuid(const uint8_t *p, unsigned n, unsigned wanted)
{
    const uint8_t base[] = { 0xfb,0x34,0x9b,0x5f,0x80,0,0,0x80,0,0x10,0,0 };
    return n == 2 ? rd(p) == wanted : n == 16 &&
           !memcmp(p, base, sizeof(base)) && rd(p + 12) == wanted && !rd(p + 14);
}

static unsigned hids_write(BtTest *s, unsigned h, const uint8_t *p, unsigned n, bool response)
{
    Attribute a;
    if (s->profile == BT_TEST_BLE_CONTROLS) {
        return bt_test_controls_write(s, h, p, n, response);
    }
    if (!attribute(s, h, &a)) { return 1; }
    if (h != 12 && h != 23 && h != 25 && h != 28 && h != 31 && h != 35 && h != 37) {
        return 3;
    }
    if (response && (h == 23 || h == 25)) { return 3; }
    if (!s->encrypted) { return 0x0f; }
    if (!s->authenticated) { return 5; }
    if (h == 12 || h == 28 || h == 35) {
        if (n != 2) { return 0x0d; }
        if (rd(p) > 1) { return 0x13; }
    } else {
        if (n != 1) { return 0x0d; }
        if (p[0] > (h == 31 || h == 37 ? 31 : 1)) { return 0x13; }
    }
    if (response && s->acl.count == BT_TEST_QUEUE) { return 0x11; }
    if (h == 12) { s->le.cccd = rd(p); }
    else if (h == 28 || h == 35) { s->le.hid_cccd[h == 35] = rd(p); }
    else if (h == 23) { s->le.suspended = p[0] == 0; }
    else if (h == 25) { s->le.protocol = p[0]; }
    else { s->le.leds = p[0]; }
    if (response) { const uint8_t reply = 0x13; bt_test_sdu(s, 4, &reply, 1); }
    return 0;
}

void bt_test_hids_att(BtTest *s, const uint8_t *p, unsigned n)
{
    uint8_t reply[23] = { 0 };
    Attribute a;
    unsigned op, start, end, used = 2;
    if (!n) { s->errors++; return; }
    op = p[0];
    if ((op & 0x40) || op == 0x1e) {
        if (op != 0x52 || n < 3 || n > 23 || hids_write(s, rd(p + 1), p + 3, n - 3, false)) {
            s->errors++;
        }
        return; /* No ATT error response to commands, including signed writes. */
    }
    if ((op & 0x80) || (op & 1)) { s->errors++; return; }
    if (n > 23) { hids_error(s, op, 0, 4); return; }
    reply[0] = op + 1;
    if (op == 2) {
        if (n != 3 || rd(p + 1) < 23) { hids_error(s, op, 0, 4); }
        else { wr(reply + 1, 23); bt_test_sdu(s, 4, reply, 3); }
        return;
    }
    if (op == 0x0a || op == 0x0c || op == 0x12) {
        if (n < 3 || (op == 0x0a && n != 3) || (op == 0x0c && n != 5)) {
            hids_error(s, op, 0, 4); return;
        }
        unsigned h = rd(p + 1), reason = 0;
        if (op == 0x12) { reason = hids_write(s, h, p + 3, n - 3, true); }
        else if (!attribute(s, h, &a)) { reason = 1; }
        else if ((reason = readable(s, &a)) == 0) {
            unsigned offset = op == 0x0c ? rd(p + 3) : 0;
            if (offset > a.length) { reason = 7; }
            else {
                unsigned count = a.length - offset;
                if (count > 22) { count = 22; }
                memcpy(reply + 1, attribute_value(&a) + offset, count);
                bt_test_sdu(s, 4, reply, count + 1);
            }
        }
        if (reason) { hids_error(s, op, h, reason); }
        return;
    }
    if (op != 4 && op != 6 && op != 8 && op != 0x10) { hids_error(s, op, 0, 6); return; }
    if ((op == 4 && n != 5) || (op == 6 && n < 7) ||
        ((op == 8 || op == 0x10) && n != 7 && n != 21)) { hids_error(s, op, 0, 4); return; }
    start = rd(p + 1); end = rd(p + 3);
    if (!start || start > end) { hids_error(s, op, start, 1); return; }
    if (op == 0x10 && !uuid(p + 5, n - 5, 0x2800) && !uuid(p + 5, n - 5, 0x2801)) {
        hids_error(s, op, start, 0x10); return;
    }
    if (op == 6) { used = 1; }
    unsigned last = s->profile == BT_TEST_BLE_CONTROLS ? BT_TEST_CONTROLS_LAST_HANDLE : 37;
    for (unsigned h = start; h <= end && h <= last; h++) {
        unsigned count, reason;
        if (!attribute(s, h, &a)) { continue; }
        if (op == 4) {
            if (used + 4 > sizeof(reply)) { break; }
            reply[1] = 1; wr(reply + used, h); wr(reply + used + 2, a.uuid); used += 4;
            continue;
        }
        if (!uuid(p + 5, op == 6 ? 2 : n - 5, a.uuid)) { continue; }
        if ((reason = readable(s, &a))) {
            /* Core Vol3 F3.4.3.3: Find By Type Value filters inaccessible
             * attributes; it must not return permission/security errors. */
            if (op == 6) { continue; }
            if (used == (op == 6 ? 1u : 2u)) { hids_error(s, op, h, reason); return; }
            break;
        }
        if (op == 6) {
            if (a.length != n - 7 || memcmp(attribute_value(&a), p + 7, a.length)) { continue; }
            if (used + 4 > sizeof(reply)) { break; }
            wr(reply + used, h); wr(reply + used + 2, a.end); used += 4;
            continue;
        }
        unsigned prefix = op == 0x10 ? 4 : 2;
        count = a.length < sizeof(reply) - 2 - prefix ? a.length : sizeof(reply) - 2 - prefix;
        unsigned size = prefix + count;
        if ((used > 2 && reply[1] != size) || used + size > sizeof(reply)) { break; }
        reply[1] = size; wr(reply + used, h);
        if (op == 0x10) { wr(reply + used + 2, a.end); }
        memcpy(reply + used + prefix, attribute_value(&a), count); used += size;
    }
    if (used == (op == 6 ? 1u : 2u)) { hids_error(s, op, start, 0x0a); }
    else { bt_test_sdu(s, 4, reply, used); }
}

bool bt_test_hids_keys(BtTest *s, uint8_t modifiers, const uint8_t usages[6])
{
    unsigned boot = s->le.protocol == 0;
    uint8_t p[11] = { 0x1b, boot ? 34 : 27, 0, modifiers, 0 };
    if (!usages || s->profile != BT_TEST_BLE_KEYBOARD || s->fault || !s->linked ||
        !s->encrypted || !s->authenticated || s->le.suspended || !s->le.hid_cccd[boot] ||
        s->acl.count == BT_TEST_QUEUE) { return false; }
    for (unsigned i = 0; i < 6; i++) {
        if (usages[i] && (usages[i] < 4 || usages[i] >= 224)) { return false; }
        for (unsigned j = 0; usages[i] && j < i; j++) {
            if (usages[j] == usages[i]) { return false; }
        }
    }
    memcpy(p + 5, usages, 6);
    bt_test_sdu(s, 4, p, sizeof(p));
    if (s->fault) { return false; }
    memcpy(s->keyboard, p + 3, 8); s->reports++;
    return true;
}

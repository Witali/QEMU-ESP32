/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Bounded diagnostic SDP: Core Vol3 B4, HID1.1.2 Table5.3. No radio/bonds. */
#ifndef BT_TEST_STANDALONE
#include "qemu/osdep.h"
#endif
#include "chardev/bt-test-internal.h"
#include <string.h>

static const uint8_t report_map[] = {
    0x05, 0x01, 0x09, 0x06, 0xa1, 0x01, 0x85, 0x01,
    0x05, 0x07, 0x19, 0xe0, 0x29, 0xe7, 0x15, 0x00,
    0x25, 0x01, 0x75, 0x01, 0x95, 0x08, 0x81, 0x02,
    0x75, 0x08, 0x95, 0x01, 0x81, 0x01,
    0x05, 0x08, 0x19, 0x01, 0x29, 0x05, 0x75, 0x01,
    0x95, 0x05, 0x91, 0x02, 0x75, 0x03, 0x95, 0x01, 0x91, 0x01,
    0x05, 0x07, 0x19, 0x00, 0x29, 0xdf, 0x15, 0x00,
    0x26, 0xdf, 0x00, 0x75, 0x08, 0x95, 0x06, 0x81, 0x00, 0xc0,
};

const uint8_t *bt_test_hid_report_map(unsigned *length)
{
    *length = sizeof(report_map);
    return report_map;
}

static unsigned be16(const uint8_t *p)
{
    return ((unsigned)p[0] << 8) | p[1];
}

static uint32_t be32(const uint8_t *p)
{
    return ((uint32_t)be16(p) << 16) | be16(p + 2);
}

static void put16(uint8_t *p, unsigned v)
{
    p[0] = v >> 8;
    p[1] = v;
}

typedef struct Element {
    const uint8_t *value;
    unsigned type, length, total;
} Element;

static bool element(const uint8_t *p, unsigned n, Element *e)
{
    unsigned size, header = 1;
    uint32_t length;
    if (!n) { return false; }
    e->type = p[0] >> 3;
    size = p[0] & 7;
    if ((e->type == 6 && size < 5) || (e->type == 1 && size > 4) ||
        (e->type == 3 && size != 1 && size != 2 && size != 4)) {
        return false;
    }
    if (size < 5) {
        length = e->type == 0 ? 0 : 1u << size;
    } else {
        header += 1u << (size - 5);
        if (n < header) { return false; }
        length = size == 5 ? p[1] : size == 6 ? be16(p + 1) : be32(p + 1);
    }
    if (length > n - header) { return false; }
    e->value = p + header;
    e->length = length;
    e->total = header + length;
    return true;
}

/* UUID aliases are compared in network order, not ATT little-endian order. */
static unsigned alias(const Element *e)
{
    static const uint8_t base[] = { 0, 0, 0x10, 0, 0x80, 0, 0, 0x80,
                                    0x5f, 0x9b, 0x34, 0xfb };
    if (e->type != 3) { return 0; }
    if (e->length == 2) { return be16(e->value); }
    if ((e->length == 4 ||
         (e->length == 16 && !memcmp(e->value + 4, base, sizeof(base)))) &&
        !be16(e->value)) {
        return be16(e->value + 2);
    }
    return 0;
}

static bool search(const uint8_t *p, unsigned n, unsigned *used, unsigned *records)
{
    Element seq, uuid;
    unsigned count = 0;
    if (!element(p, n, &seq) || seq.type != 6 || !seq.length) { return false; }
    *records = 3; /* HID handle0x10001 and DeviceID handle0x10002. */
    for (unsigned at = 0; at < seq.length; at += uuid.total) {
        unsigned id;
        if (!element(seq.value + at, seq.length - at, &uuid) || uuid.type != 3 ||
            (uuid.length != 2 && uuid.length != 4 && uuid.length != 16) || ++count > 12) {
            return false;
        }
        id = alias(&uuid);
        if (id != 0x1002 && id != 0x1124 && id != 0x100 && id != 0x11) {
            *records &= ~1u;
        }
        if (id != 0x1002 && id != 0x1200) { *records &= ~2u; }
    }
    *used = seq.total;
    return true;
}

typedef struct Filter {
    unsigned first[12], last[12], count;
} Filter;

static bool attributes(const uint8_t *p, unsigned n, unsigned *used, Filter *f)
{
    Element seq, item;
    f->count = 0;
    if (!element(p, n, &seq) || seq.type != 6 || !seq.length) { return false; }
    for (unsigned at = 0; at < seq.length; at += item.total) {
        unsigned first, last;
        if (!element(seq.value + at, seq.length - at, &item) || item.type != 1 ||
            (item.length != 2 && item.length != 4) || f->count == 12) {
            return false;
        }
        first = be16(item.value);
        last = item.length == 2 ? first : be16(item.value + 2);
        if (first > last || (f->count && first <= f->last[f->count - 1])) {
            return false;
        }
        f->first[f->count] = first;
        f->last[f->count++] = last;
    }
    *used = seq.total;
    return true;
}

typedef struct Buffer {
    uint8_t data[1024];
    unsigned used;
    bool failed;
} Buffer;

static void append(Buffer *b, const uint8_t *p, unsigned n)
{
    if (n > sizeof(b->data) - b->used) { b->failed = true; return; }
    memcpy(b->data + b->used, p, n);
    b->used += n;
}

static void attr(Buffer *b, const Filter *f, unsigned id, const uint8_t *p, unsigned n)
{
    const uint8_t key[] = { 9, id >> 8, id };
    for (unsigned i = 0; i < f->count; i++) {
        if (id >= f->first[i] && id <= f->last[i]) {
            append(b, key, sizeof(key));
            append(b, p, n);
            return;
        }
    }
}

static void number(Buffer *b, const Filter *f, unsigned id, unsigned value)
{
    const uint8_t p[] = { 9, value >> 8, value };
    attr(b, f, id, p, sizeof(p));
}

static void byte(Buffer *b, const Filter *f, unsigned id, unsigned value, bool boolean)
{
    const uint8_t p[] = { boolean ? 0x28 : 8, value };
    attr(b, f, id, p, sizeof(p));
}

static unsigned sequence(Buffer *b)
{
    const uint8_t p[] = { 0x36, 0, 0 };
    unsigned at = b->used;
    append(b, p, 3);
    return at;
}

static void end_sequence(Buffer *b, unsigned at)
{
    if (!b->failed) { put16(b->data + at + 1, b->used - at - 3); }
}

static void record(Buffer *b, unsigned which, const Filter *f)
{
    const uint8_t handle[] = { 0x0a, 0, 1, 0, which };
    const uint8_t hid[] = { 0x35, 3, 0x19, 0x11, 0x24 };
    const uint8_t did[] = { 0x35, 3, 0x19, 0x12, 0 };
    const uint8_t browse[] = { 0x35, 3, 0x19, 0x10, 2 };
    const uint8_t control[] = { 0x35, 13, 0x35, 6, 0x19, 1, 0, 9, 0, 0x11,
                                0x35, 3, 0x19, 0, 0x11 };
    const uint8_t interrupt[] = { 0x35, 15, 0x35, 13,
        0x35, 6, 0x19, 1, 0, 9, 0, 0x13, 0x35, 3, 0x19, 0, 0x11 };
    const uint8_t language[] = { 0x35, 9, 9, 0x65, 0x6e, 9, 0, 106, 9, 1, 0 };
    const uint8_t profile[] = { 0x35, 8, 0x35, 6, 0x19, 0x11, 0x24, 9, 1, 1 };
    const uint8_t langid[] = { 0x35, 8, 0x35, 6, 9, 4, 9, 9, 1, 0 };
    const uint8_t name[] = { 0x25, 11, 'K', 'b', 'd', ' ', 'F', 'i', 'x', 't', 'u', 'r', 'e' };
    uint8_t descriptor[sizeof(report_map) + 8] = {
        0x35, sizeof(report_map) + 6, 0x35, sizeof(report_map) + 4,
        8, 0x22, 0x25, sizeof(report_map)
    };
    unsigned at = sequence(b);
    attr(b, f, 0, handle, sizeof(handle));
    attr(b, f, 1, which == 1 ? hid : did, sizeof(hid));
    if (which == 1) { attr(b, f, 4, control, sizeof(control)); }
    attr(b, f, 5, browse, sizeof(browse));
    if (which == 1) {
        attr(b, f, 6, language, sizeof(language));
        attr(b, f, 9, profile, sizeof(profile));
        attr(b, f, 0x0d, interrupt, sizeof(interrupt));
        attr(b, f, 0x100, name, sizeof(name));
        number(b, f, 0x201, 0x111);
        byte(b, f, 0x202, 0x40, false);
        byte(b, f, 0x203, 0, false);
        byte(b, f, 0x204, 0, true); /* No virtual cable/reconnect persistence. */
        byte(b, f, 0x205, 0, true);
        memcpy(descriptor + 8, report_map, sizeof(report_map));
        attr(b, f, 0x206, descriptor, sizeof(descriptor));
        attr(b, f, 0x207, langid, sizeof(langid));
        byte(b, f, 0x209, 0, true);
        byte(b, f, 0x20a, 0, true);
        byte(b, f, 0x20d, 0, true);
        byte(b, f, 0x20e, 1, true);
    } else {
        number(b, f, 0x200, 0x103);
        number(b, f, 0x201, 0xffff); /* Unassigned diagnostic placeholder. */
        number(b, f, 0x202, 1);
        number(b, f, 0x203, 1);
        byte(b, f, 0x204, 1, true);
        number(b, f, 0x205, 1); /* VendorIDSource: Bluetooth SIG namespace. */
    }
    end_sequence(b, at);
}

static void error(BtTest *s, const uint8_t *p, unsigned code)
{
    uint8_t reply[] = { 1, p[1], p[2], 0, 2, 0, code };
    bt_test_sdu(s, s->channel[2].peer, reply, sizeof(reply));
}

void bt_test_sdp(BtTest *s, const uint8_t *p, unsigned n)
{
    uint8_t reply[128] = { 0 };
    unsigned op, at = 5, used, records = 0, maximum, prefix, part;
    unsigned mtu = s->channel[2].peer_mtu;
    Filter filter;
    BtTestSdp *state = &s->sdp;
    if (n < 3) { s->errors++; return; }
    if (n < 5 || n > 128 || be16(p + 3) != n - 5) { error(s, p, 4); return; }
    op = p[0];
    if (op != 2 && op != 4 && op != 6) { error(s, p, 3); return; }
    if (op == 4) {
        if (n < at + 4) { error(s, p, 3); return; }
        uint32_t handle = be32(p + at);
        if (handle != 0x10001 && handle != 0x10002) { error(s, p, 2); return; }
        records = handle == 0x10001 ? 1 : 2;
        at += 4;
    } else {
        if (!search(p + at, n - at, &used, &records)) { error(s, p, 3); return; }
        at += used;
    }
    if (n - at < 3) { error(s, p, 3); return; }
    maximum = be16(p + at);
    at += 2;
    if (maximum < (op == 2 ? 1u : 7u)) { error(s, p, 3); return; }
    if (op != 2) {
        if (!attributes(p + at, n - at, &used, &filter)) { error(s, p, 3); return; }
        at += used;
    }
    if (at == n || n - at != 1u + p[at] || p[at] > 16) { error(s, p, 5); return; }
    prefix = at - 5;
    if (p[at]) {
        if (op == 2 || p[at] != 4 || !state->active || op != state->operation ||
            be16(p + at + 1) != state->epoch || be16(p + at + 3) != state->offset ||
            state->request_length != prefix || memcmp(state->request, p + 5, prefix)) {
            error(s, p, 5); return;
        }
    } else {
        state->active = false;
        state->offset = 0;
        if (op != 2) {
            Buffer b = { { 0 }, 0, false };
            unsigned outer = op == 6 ? sequence(&b) : 0;
            if (records & 1) { record(&b, 1, &filter); }
            if (records & 2) { record(&b, 2, &filter); }
            if (op == 6) { end_sequence(&b, outer); }
            if (b.failed) { error(s, p, 6); return; }
            memcpy(state->response, b.data, b.used);
            state->response_length = b.used;
            state->request_length = prefix;
            state->operation = op;
            memcpy(state->request, p + 5, prefix);
            if (!++state->epoch) { state->epoch++; }
        }
    }
    reply[0] = op + 1;
    memcpy(reply + 1, p + 1, 2);
    if (op == 2) {
        unsigned total = !!(records & 1) + !!(records & 2), count = 0;
        used = 9;
        for (unsigned i = 1; i <= 2 && count < maximum; i++) {
            if (records & (1u << (i - 1))) {
                const uint8_t handle[] = { 0, 1, 0, i };
                memcpy(reply + used, handle, sizeof(handle));
                used += 4;
                count++;
            }
        }
        /* TotalServiceRecordCount is limited to MaximumServiceRecordCount. */
        if (total > maximum) { total = maximum; }
        put16(reply + 5, total);
        put16(reply + 7, count);
        reply[used++] = 0;
    } else {
        if (mtu > sizeof(reply)) { mtu = sizeof(reply); }
        part = state->response_length - state->offset;
        if (part > maximum) { part = maximum; }
        if (part > mtu - 12) { part = mtu - 12; }
        put16(reply + 5, part);
        memcpy(reply + 7, state->response + state->offset, part);
        state->offset += part;
        used = part + 7;
        state->active = state->offset < state->response_length;
        reply[used++] = state->active ? 4 : 0;
        if (state->active) {
            put16(reply + used, state->epoch);
            put16(reply + used + 2, state->offset);
            used += 4;
        }
    }
    put16(reply + 3, used - 5);
    bt_test_sdu(s, s->channel[2].peer, reply, used);
}

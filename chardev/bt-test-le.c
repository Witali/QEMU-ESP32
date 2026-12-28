/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Fixed LE/GATT fixtures; HIDS LE Rand uses an injected established provider.
 * No radio or Security Manager implementation. */
#ifndef BT_TEST_STANDALONE
#include "qemu/osdep.h"
#endif
#include "chardev/bt-test-internal.h"
#include <string.h>

enum {
    H_VERSION = 0x1001, H_SUPPORTED = 0x1002, H_FEATURES = 0x1003,
    H_ADDRESS = 0x1009, LE_MASK = 0x2001, LE_BUFFER = 0x2002,
    LE_FEATURES = 0x2003, LE_SCAN_PARAMETERS = 0x200b,
    LE_SCAN_ENABLE = 0x200c, LE_CREATE = 0x200d, LE_REMOTE_FEATURES = 0x2016,
};

/* Private-use test service/characteristic UUIDs, in ATT little-endian order.
 * Text: 7e57b100-7a2d-4f3a-9b16-544553540001 (service), ...0002 (value).
 * They make no Assigned Numbers or standard serial-port profile claim. */
static const uint8_t data_service[16] = {
    1, 0, 0x54, 0x53, 0x45, 0x54, 0x16, 0x9b,
    0x3a, 0x4f, 0x2d, 0x7a, 0, 0xb1, 0x57, 0x7e,
};
static const uint8_t data_value[16] = {
    2, 0, 0x54, 0x53, 0x45, 0x54, 0x16, 0x9b,
    0x3a, 0x4f, 0x2d, 0x7a, 0, 0xb1, 0x57, 0x7e,
};

static uint16_t get16(const uint8_t *p)
{
    return p[0] | ((uint16_t)p[1] << 8);
}

static void put16(uint8_t *p, unsigned v)
{
    p[0] = v;
    p[1] = v >> 8;
}

void bt_test_le_defaults(BtTest *s)
{
    memset(&s->le, 0, sizeof(s->le));
    s->le.event_mask = 0x1f; /* Core default: original five LE subevents. */
    /* Core7.8.10: passive, interval/window0x0010, public own address. */
    s->le.scan_parameters = true;
    s->le.battery = 100;
    s->le.temperature = 2000;
    s->le.protocol = 1; /* HIDS Report Protocol is the per-connection default. */
}

int bt_test_le_command_length(const BtTest *s, uint16_t opcode)
{
    if (s->profile == BT_TEST_BLE_KEYBOARD && opcode == 0x2019) { return 28; }
    if (s->profile == BT_TEST_BLE_KEYBOARD && opcode == 0x2018) { return 0; }
    if (s->profile == BT_TEST_BLE_KEYBOARD && opcode == 0x041d) { return 2; }
    switch (opcode) {
    case H_VERSION: case H_SUPPORTED: case H_FEATURES: case H_ADDRESS:
    case LE_BUFFER: case LE_FEATURES: return 0;
    case LE_MASK: return 8;
    case LE_SCAN_PARAMETERS: return 7;
    case LE_SCAN_ENABLE: case LE_REMOTE_FEATURES: return 2;
    case LE_CREATE: return 25;
    default: return -1;
    }
}

static void advertising(BtTest *s)
{
    const BtTestProfileInfo *profile = bt_test_profile_info(s->profile);
    uint8_t report[44] = { 2, 1, 0, 0 }; /* subevent, count, ADV_IND, public */
    uint8_t *ad = report + 11;
    unsigned n = 0, name = strlen(profile->device_name);

    memcpy(report + 4, profile->address, 6);
    ad[n++] = 2;
    ad[n++] = 1;
    ad[n++] = 6; /* General discoverable, BR/EDR not supported. */
    if (s->profile == BT_TEST_BLE_KEYBOARD) {
        ad[n++] = 7;
        ad[n++] = 3;
        put16(ad + n, 0x1812); put16(ad + n + 2, 0x180f);
        put16(ad + n + 4, 0x180a); n += 6;
        ad[n++] = 3; ad[n++] = 0x19; /* Keyboard appearance. */
        put16(ad + n, 0x03c1); n += 2;
    } else if (s->profile == BT_TEST_BLE_SENSOR) {
        ad[n++] = 5;
        ad[n++] = 3; /* Complete list of 16-bit service UUIDs. */
        put16(ad + n, 0x180f);
        put16(ad + n + 2, 0x181a);
        n += 4;
    } else {
        ad[n++] = 17;
        ad[n++] = 7; /* Complete list of 128-bit service UUIDs. */
        memcpy(ad + n, data_service, 16);
        n += 16;
    }
    /* Both fixed names and their AD headers fit the legacy 31-octet limit. */
    ad[n++] = name + 1;
    ad[n++] = 9;
    memcpy(ad + n, profile->device_name, name);
    n += name;
    report[10] = n;
    report[11 + n] = (uint8_t)-30; /* Constant synthetic RSSI. */
    bt_test_meta(s, report, n + 12);
}

static bool scan_range(const uint8_t *p)
{
    unsigned interval = get16(p), window = get16(p + 2);
    return interval >= 4 && interval <= 0x4000 && window >= 4 &&
           window <= interval;
}

void bt_test_le_command(BtTest *s, uint16_t opcode, const uint8_t *p)
{
    uint8_t result[64] = { 0 };
    const BtTestProfileInfo *profile = bt_test_profile_info(s->profile);

    switch (opcode) {
    case H_SUPPORTED:
        /* Core Vol4 E6.27: only the implemented subset, no security bits. */
        result[0] = 0x20; /* Disconnect. */
        result[5] = 0xc0; /* Set Event Mask, Reset. */
        result[10] = 0xe0; /* Host flow control/buffer/completed packets. */
        result[14] = 0xa8; /* Version, supported features, Read Buffer Size. */
        result[15] = 2; /* Read BD_ADDR (public controller fixture). */
        result[25] = 7; /* LE mask, buffer, features. */
        result[26] = 0x1c; /* LE scan parameters/enable/create. */
        result[27] = 0x20; /* LE Read Remote Features. */
        if (s->profile == BT_TEST_BLE_KEYBOARD) {
            result[2] = 0x80; /* Read Remote Version Information. */
            result[27] |= 0x80; /* LE Rand. */
            result[28] = 1; /* LE Start Encryption. */
        }
        bt_test_complete(s, opcode, 0, result, 64);
        return;
    case H_VERSION:
        result[0] = result[3] = 6; /* HCI/LMP 4.0 layout, subset only. */
        result[1] = result[6] = 2; /* Local fixture revision. */
        result[4] = result[5] = 0xff; /* Unassigned manufacturer placeholder. */
        bt_test_complete(s, opcode, 0, result, 8);
        return;
    case 0x041d: {
        /* Core Vol4 E7.1.23/7.7.12: Command Status, then the synthetic
         * peer's version completion. No actual LL feature exchange. */
        unsigned handle = get16(p);
        unsigned status = handle > 0x0eff ? 0x12 :
                          !s->linked || handle != BT_TEST_HANDLE ? 2 : 0;
        bt_test_status(s, opcode, status);
        if (!status) {
            const uint8_t version[] = {0, BT_TEST_HANDLE, 0, 6, 0xff, 0xff, 2, 0};
            bt_test_event(s, 0x0c, version, sizeof(version));
        }
        return;
    }
    case 0x2018: {
        /* Core Vol4 E7.8.23. No constant production entropy or fallback. */
        uint8_t random[8] = {0};
        bool success = s->entropy && s->entropy(s->entropy_opaque, random);
        if (!success) { memset(random, 0, sizeof(random)); }
        bt_test_complete(s, opcode, success ? 0 : 3, random, sizeof(random));
        return;
    }
    case H_FEATURES:
        result[4] = 0x60; /* BR/EDR Not Supported, LE Supported (Controller). */
        bt_test_complete(s, opcode, 0, result, 8);
        return;
    case H_ADDRESS: {
        const uint8_t address[] = { 0xf0, 0, 0, 0, 0, 2 };
        bt_test_complete(s, opcode, 0, address, sizeof(address));
        return;
    }
    case LE_BUFFER:
        put16(result, BT_TEST_ACL_MTU);
        result[2] = 1; /* Same one controller ACL credit as the common engine. */
        bt_test_complete(s, opcode, 0, result, 3);
        return;
    case LE_FEATURES:
        if (s->profile == BT_TEST_BLE_KEYBOARD) { result[0] = 1; } /* Simulated encryption. */
        bt_test_complete(s, opcode, 0, result, 8);
        return;
    case LE_MASK:
        s->le.event_mask = 0;
        for (unsigned i = 0; i < 8; i++) {
            s->le.event_mask |= (uint64_t)p[i] << (8 * i);
        }
        break;
    case LE_SCAN_PARAMETERS:
        if (s->le.scanning) {
            bt_test_complete(s, opcode, 0x0c, NULL, 0);
            return;
        }
        if (p[0] > 1 || !scan_range(p + 1) || p[5] || p[6]) {
            bt_test_complete(s, opcode, 0x12, NULL, 0);
            return;
        }
        s->le.scan_parameters = true;
        break;
    case LE_SCAN_ENABLE:
        /* Core7.8.11: Filter_Duplicates is ignored for disable. */
        if (p[0] > 1 ||
            (p[0] && (p[1] > 1 || !s->le.scan_parameters || s->linked))) {
            bt_test_complete(s, opcode, 0x12, NULL, 0);
            return;
        }
        s->le.scanning = p[0];
        bt_test_complete(s, opcode, 0, NULL, 0);
        if (p[0]) {
            /* A finite observation, no background timer or repeated radio. */
            advertising(s);
        }
        return;
    case LE_CREATE: {
        unsigned minimum = get16(p + 13), maximum = get16(p + 15);
        unsigned latency = get16(p + 17), timeout = get16(p + 19);
        uint8_t connected[19] = { 1, 0, BT_TEST_HANDLE, 0, 0, 0 };

        if (s->linked || s->le.scanning) {
            bt_test_status(s, opcode, 0x0c);
            return;
        }
        if (!scan_range(p) || p[4] || p[5] || p[12] ||
            minimum < 6 || maximum > 3200 || minimum > maximum ||
            latency > 499 || timeout < 10 || timeout > 3200 ||
            timeout * 4u <= (latency + 1u) * maximum ||
            get16(p + 21) > get16(p + 23)) {
            bt_test_status(s, opcode, 0x12);
            return;
        }
        bt_test_status(s, opcode, 0);
        if (memcmp(p + 6, profile->address, 6) ||
            s->scenario == BT_TEST_REJECT_CONNECTION) {
            connected[1] = 0x3e;
        }
        memcpy(connected + 6, profile->address, 6);
        put16(connected + 12, minimum);
        put16(connected + 14, latency);
        put16(connected + 16, timeout);
        s->linked = !connected[1];
        s->le.cccd = 0;
        bt_test_meta(s, connected, sizeof(connected));
        return;
    }
    case LE_REMOTE_FEATURES:
        bt_test_status(s, opcode, s->linked && get16(p) == BT_TEST_HANDLE ? 0 : 2);
        if (s->linked && get16(p) == BT_TEST_HANDLE) {
            uint8_t features[12] = { 4, 0, BT_TEST_HANDLE, 0 };
            if (s->profile == BT_TEST_BLE_KEYBOARD) { features[4] = 1; }
            bt_test_meta(s, features, sizeof(features));
        }
        return;
    case 0x2019: {
        /* Public diagnostic store/controller fixture, NOT a secret, cipher,
         * SMP/debug key or proof of actual link-layer encryption. SC store
         * restoration uses zero EDiv/Rand and an explicit public test vector. */
        const uint8_t fixture[26] = { 0,0,0,0,0,0,0,0,0,0,
            0x31,0x32,0x33,0x34,0x35,0x36,0x37,0x38,
            0x39,0x3a,0x3b,0x3c,0x3d,0x3e,0x3f,0x40 };
        uint8_t encrypted[] = { 0, BT_TEST_HANDLE, 0, 1 };
        if (s->profile != BT_TEST_BLE_KEYBOARD) {
            bt_test_complete(s, opcode, 1, NULL, 0); return;
        }
        if (!s->linked || get16(p) != BT_TEST_HANDLE || s->encrypted) {
            bt_test_status(s, opcode, !s->linked || get16(p) != BT_TEST_HANDLE ? 2 : 0x0c);
            return;
        }
        bt_test_status(s, opcode, 0);
        encrypted[0] = memcmp(p + 2, fixture, sizeof(fixture)) ? 6 :
                       s->scenario == BT_TEST_REJECT_ENCRYPTION ? 5 : 0;
        encrypted[3] = !encrypted[0];
        s->encrypted = s->authenticated = !encrypted[0];
        bt_test_event(s, 8, encrypted, sizeof(encrypted));
        if (encrypted[0] == 5) { bt_test_auth_failure(s); }
        return;
    }
    default:
        bt_test_complete(s, opcode, 1, NULL, 0);
        return;
    }
    bt_test_complete(s, opcode, 0, NULL, 0);
}

typedef struct Attribute {
    uint8_t uuid[16], value[BT_TEST_DATA_MAX];
    unsigned uuid_length, length, end;
    bool writable;
} Attribute;

static void short_uuid(Attribute *a, unsigned uuid)
{
    put16(a->uuid, uuid);
    a->uuid_length = 2;
}

static void short_value(Attribute *a, unsigned value)
{
    put16(a->value, value);
    a->length = 2;
}

static void declaration(Attribute *a, unsigned properties,
                        unsigned handle, unsigned uuid)
{
    a->value[0] = properties;
    put16(a->value + 1, handle);
    put16(a->value + 3, uuid);
    a->length = 5;
}

static unsigned last_handle(const BtTest *s)
{
    return s->profile == BT_TEST_BLE_SENSOR ? 15 : 12;
}

static bool attribute(const BtTest *s, unsigned handle, Attribute *a)
{
    memset(a, 0, sizeof(*a));
    a->end = handle;
    if (!handle || handle > last_handle(s)) {
        return false;
    }
    switch (handle) {
    case 1: case 6: case 9: case 13:
        short_uuid(a, 0x2800);
        short_value(a, handle == 1 ? 0x1800 : handle == 6 ? 0x1801 :
                       handle == 9 ? 0x180f : 0x181a);
        a->end = handle == 1 ? 5 : handle == 6 ? 8 :
                 handle == 9 ? 12 : 15;
        if (handle == 9 && s->profile == BT_TEST_BLE_DATA) {
            memcpy(a->value, data_service, 16);
            a->length = 16;
        }
        break;
    case 2: case 4: case 7: case 10: case 14:
        short_uuid(a, 0x2803);
        declaration(a, handle == 10 ? 0x12 : 2, handle + 1,
                    handle == 2 ? 0x2a00 : handle == 4 ? 0x2a01 :
                    handle == 7 ? 0x2b3a : handle == 10 ? 0x2a19 : 0x2a6e);
        if (handle == 10 && s->profile == BT_TEST_BLE_DATA) {
            a->value[0] = 0x1e; /* Read, Write Without Response, Write, Notify. */
            memcpy(a->value + 3, data_value, 16);
            a->length = 19;
        }
        break;
    case 3: {
        const char *name = bt_test_profile_info(s->profile)->device_name;
        short_uuid(a, 0x2a00);
        a->length = strlen(name);
        memcpy(a->value, name, a->length);
        break;
    }
    case 5:
        short_uuid(a, 0x2a01);
        short_value(a, 0); /* Unknown appearance. */
        break;
    case 8:
        short_uuid(a, 0x2b3a);
        a->length = 1; /* No EATT or other server feature. */
        break;
    case 11:
        short_uuid(a, 0x2a19);
        a->value[0] = s->le.battery;
        a->length = 1;
        if (s->profile == BT_TEST_BLE_DATA) {
            memcpy(a->uuid, data_value, 16);
            a->uuid_length = 16;
            memcpy(a->value, s->le.data, s->le.data_length);
            a->length = s->le.data_length;
            a->writable = true;
        }
        break;
    case 12:
        short_uuid(a, 0x2902);
        short_value(a, s->le.cccd);
        a->writable = true;
        break;
    case 15:
        short_uuid(a, 0x2a6e);
        short_value(a, (uint16_t)s->le.temperature);
        break;
    default:
        return false;
    }
    return true;
}

static bool uuid_is(const uint8_t *p, unsigned length, unsigned uuid)
{
    static const uint8_t base[16] = {
        0xfb, 0x34, 0x9b, 0x5f, 0x80, 0, 0, 0x80,
        0, 0x10, 0, 0, 0, 0, 0, 0,
    };
    return length == 2 ? get16(p) == uuid :
           length == 16 && !memcmp(p, base, 12) &&
           get16(p + 12) == uuid && !p[14] && !p[15];
}

static bool uuid_matches(const Attribute *a, const uint8_t *p, unsigned length)
{
    return a->uuid_length == 2 ? uuid_is(p, length, get16(a->uuid)) :
           length == 16 && !memcmp(a->uuid, p, 16);
}

static void att_error(BtTest *s, unsigned opcode, unsigned handle, unsigned error)
{
    uint8_t reply[] = { 1, opcode, handle, handle >> 8, error };
    bt_test_sdu(s, 4, reply, sizeof(reply));
}

static void notify(BtTest *s, const uint8_t *value, unsigned length)
{
    uint8_t reply[BT_TEST_ATT_MTU] = { 0x1b, 11, 0 };
    memcpy(reply + 3, value, length);
    bt_test_sdu(s, 4, reply, length + 3);
    if (!s->fault) {
        s->reports++;
    }
}

static unsigned write_attribute(BtTest *s, unsigned handle,
                                const uint8_t *value, unsigned length,
                                bool request)
{
    Attribute a;
    unsigned needed = request;

    if (!attribute(s, handle, &a)) {
        return 1;
    }
    if (!a.writable) {
        return 3;
    }
    if (handle == 12) {
        if (length != 2) {
            return 0x0d;
        }
        if (get16(value) > 1) {
            return 0x13; /* Value Not Allowed: no indication property. */
        }
    } else {
        if (length > BT_TEST_DATA_MAX) {
            return 0x0d;
        }
        needed += s->le.cccd != 0;
    }
    if (s->acl.count + needed > BT_TEST_QUEUE) {
        return 0x11; /* Insufficient Resources; do not mutate the value. */
    }
    if (handle == 12) {
        s->le.cccd = get16(value);
    } else {
        memset(s->le.data, 0, sizeof(s->le.data));
        memcpy(s->le.data, value, length);
        s->le.data_length = length;
    }
    if (request) {
        const uint8_t response = 0x13;
        bt_test_sdu(s, 4, &response, 1);
    }
    if (handle == 11 && s->le.cccd) {
        /* Deterministic loopback: response precedes the optional notification. */
        notify(s, value, length);
    }
    return 0;
}

void bt_test_att(BtTest *s, const uint8_t *p, unsigned n)
{
    uint8_t reply[BT_TEST_ATT_MTU] = { 0 };
    unsigned op, handle = 0, end = 0, used = 0, error = 0;
    Attribute a;

    if (s->profile == BT_TEST_BLE_KEYBOARD) {
        bt_test_hids_att(s, p, n);
        return;
    }

    if (!n) {
        s->errors++;
        return;
    }
    op = p[0];
    if ((op & 0x40) || op == 0x1e) {
        /* Commands never generate Error Response, including signed/unknown. */
        if (op == 0x52 && n >= 3 && n <= BT_TEST_ATT_MTU) {
            if (write_attribute(s, get16(p + 1), p + 3, n - 3, false)) {
                s->errors++;
            }
        } else {
            s->errors++;
        }
        return;
    }
    if (op & 0x80 || op == 1 || (op & 1)) {
        /* This endpoint is an ATT server, not a client or signature verifier. */
        s->errors++;
        return;
    }
    if (n > BT_TEST_ATT_MTU) {
        att_error(s, op, 0, 4);
        return;
    }
    if (op == 2) {
        if (n != 3 || get16(p + 1) < BT_TEST_ATT_MTU) {
            att_error(s, op, 0, 4);
        } else {
            reply[0] = 3;
            put16(reply + 1, BT_TEST_ATT_MTU);
            bt_test_sdu(s, 4, reply, 3);
        }
        return;
    }
    if (op == 0x0a || op == 0x0c || op == 0x12) {
        if ((op == 0x0a && n != 3) || (op == 0x0c && n != 5) || n < 3) {
            att_error(s, op, 0, 4);
            return;
        }
        handle = get16(p + 1);
        if (op == 0x12) {
            error = write_attribute(s, handle, p + 3, n - 3, true);
        } else if (!attribute(s, handle, &a)) {
            error = 1;
        } else {
            unsigned offset = op == 0x0c ? get16(p + 3) : 0;
            if (offset > a.length) {
                error = 7;
            } else {
                reply[0] = op + 1;
                used = a.length - offset;
                if (used > BT_TEST_ATT_MTU - 1) {
                    used = BT_TEST_ATT_MTU - 1;
                }
                memcpy(reply + 1, a.value + offset, used);
                bt_test_sdu(s, 4, reply, used + 1);
            }
        }
        if (error) {
            att_error(s, op, handle, error);
        }
        return;
    }
    if (op != 4 && op != 6 && op != 8 && op != 0x10) {
        att_error(s, op, 0, 6);
        return;
    }
    if ((op == 4 && n != 5) || (op == 6 && n < 7) ||
        ((op == 8 || op == 0x10) && n != 7 && n != 21)) {
        att_error(s, op, 0, 4);
        return;
    }
    handle = get16(p + 1);
    end = get16(p + 3);
    if (!handle || handle > end) {
        att_error(s, op, handle, 1);
        return;
    }
    if (op == 0x10 && !uuid_is(p + 5, n - 5, 0x2800) &&
        !uuid_is(p + 5, n - 5, 0x2801)) {
        att_error(s, op, handle, 0x10);
        return;
    }
    reply[0] = op + 1;
    used = op == 6 ? 1 : 2;
    for (unsigned h = handle; h <= end && h <= last_handle(s); h++) {
        unsigned size, length;

        if (!attribute(s, h, &a)) {
            continue;
        }
        if (op == 4) {
            size = 2 + a.uuid_length;
            if (used > 2 && reply[1] != (a.uuid_length == 2 ? 1 : 2)) {
                break;
            }
            if (used + size > sizeof(reply)) {
                break;
            }
            reply[1] = a.uuid_length == 2 ? 1 : 2;
            put16(reply + used, h);
            memcpy(reply + used + 2, a.uuid, a.uuid_length);
        } else if (op == 6) {
            if (!uuid_matches(&a, p + 5, 2) || a.length != n - 7 ||
                memcmp(a.value, p + 7, a.length)) {
                continue;
            }
            size = 4;
            if (used + size > sizeof(reply)) {
                break;
            }
            put16(reply + used, h);
            put16(reply + used + 2, a.end);
        } else {
            if (!uuid_matches(&a, p + 5, n - 5)) {
                continue;
            }
            length = a.length;
            size = op == 0x10 ? 4 : 2;
            if (length > BT_TEST_ATT_MTU - 2 - size) {
                length = BT_TEST_ATT_MTU - 2 - size;
            }
            size += length;
            if ((used > 2 && reply[1] != size) || used + size > sizeof(reply)) {
                break;
            }
            reply[1] = size;
            put16(reply + used, h);
            if (op == 0x10) {
                put16(reply + used + 2, a.end);
            }
            memcpy(reply + used + size - length, a.value, length);
        }
        used += size;
    }
    if (used == (op == 6 ? 1u : 2u)) {
        att_error(s, op, handle, 0x0a);
    } else {
        bt_test_sdu(s, 4, reply, used);
    }
}

bool bt_test_sensor(BtTest *s, unsigned battery, int temperature)
{
    bool changed = battery != s->le.battery;

    if (s->profile != BT_TEST_BLE_SENSOR || s->fault || battery > 100 ||
        (temperature != INT16_MIN &&
         (temperature < -27315 || temperature > INT16_MAX)) ||
        (s->linked && s->le.cccd && changed && s->acl.count == BT_TEST_QUEUE)) {
        return false;
    }
    s->le.battery = battery;
    s->le.temperature = temperature;
    if (s->linked && s->le.cccd && changed) {
        notify(s, &s->le.battery, 1);
    }
    return !s->fault;
}

bool bt_test_data(BtTest *s, const uint8_t *data, size_t length)
{
    if (s->profile != BT_TEST_BLE_DATA || s->fault || length > BT_TEST_DATA_MAX ||
        (length && !data) ||
        (s->linked && s->le.cccd && s->acl.count == BT_TEST_QUEUE)) {
        return false;
    }
    memset(s->le.data, 0, sizeof(s->le.data));
    if (length) {
        memcpy(s->le.data, data, length);
    }
    s->le.data_length = length;
    if (s->linked && s->le.cccd) {
        notify(s, s->le.data, length);
    }
    return !s->fault;
}

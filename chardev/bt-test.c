/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * Explicitly synthetic H4 controller and selectable device fixtures.
 * Core v6.0 Vol 4 A/E (H4/HCI), Vol 3 A (Basic L2CAP), HID 1.1.2.
 * This file intentionally uses only ISO C, for independent bounded tests.
 */
#ifndef BT_TEST_STANDALONE
#include "qemu/osdep.h"
#endif
#include "chardev/bt-test-internal.h"
#include <string.h>

enum {
    ACT_COMMAND = 1, ACT_CONTROLLER = 2, ACT_BOOT = 4,
    H_INQUIRY = 0x0401, H_CREATE = 0x0405, H_DISCONNECT = 0x0406,
    H_REJECT = 0x040a, H_LINK_REPLY = 0x040b, H_LINK_NEG = 0x040c,
    H_PIN_NEG = 0x040e, H_AUTH = 0x0411, H_ENCRYPT = 0x0413,
    H_IO_REPLY = 0x042b, H_CONFIRM = 0x042c, H_CONFIRM_NEG = 0x042d,
    H_PASSKEY_NEG = 0x042f, H_OOB_NEG = 0x0433,
    H_MASK = 0x0c01, H_RESET = 0x0c03, H_SCAN = 0x0c1a,
    H_FLOW = 0x0c31, H_HOST_BUFFER = 0x0c33, H_HOST_DONE = 0x0c35,
    H_INQUIRY_MODE = 0x0c45, H_SSP = 0x0c56,
    H_SUPPORTED = 0x1002, H_BUFFER = 0x1005, H_KEY_SIZE = 0x1408,
};

/* Public, fixed test identity and numeric challenge; never copied from a host. */
static const char *const scenarios[] = {
    "confirm", "passkey", "reject-connection", "reject-auth",
    "unauthenticated", "reject-encryption", "short-key", "reject-boot",
    "busy-boot",
};

static uint16_t get16(const uint8_t *p)
{
    return p[0] | ((uint16_t)p[1] << 8);
}

static void put16(uint8_t *p, unsigned value)
{
    p[0] = value;
    p[1] = value >> 8;
}

static BtTestPacket *push(BtTestQueue *q)
{
    BtTestPacket *p;

    if (q->count == BT_TEST_QUEUE) {
        return NULL;
    }
    p = &q->packet[(q->head + q->count++) % BT_TEST_QUEUE];
    memset(p, 0, sizeof(*p));
    return p;
}

static void pop(BtTestQueue *q)
{
    memset(&q->packet[q->head], 0, sizeof(q->packet[0]));
    q->head = (q->head + 1) % BT_TEST_QUEUE;
    q->count--;
}

static void fault(BtTest *s)
{
    BtTestPacket *p;

    if (s->fault) {
        return;
    }
    s->fault = true;
    s->errors++;
    /* Complete any already-started H4 output before this terminal error. */
    memset(&s->events, 0, sizeof(s->events));
    memset(&s->acl, 0, sizeof(s->acl));
    s->output.actions = 0;
    s->linked = s->authenticated = s->encrypted = s->boot = false;
    p = push(&s->events);
    p->length = 4;
    p->data[0] = 4;
    p->data[1] = 0x10; /* Hardware Error, diagnostic implementation code. */
    p->data[2] = 1;
    p->data[3] = 1;
}

static void event(BtTest *s, uint8_t code, const uint8_t *data,
                  unsigned length, uint8_t actions)
{
    BtTestPacket *p;

    if (s->fault) {
        return;
    }
    /* Command/credit events cannot be masked (Core Vol 4 E 7.3.1). */
    if (code != 0x0e && code != 0x0f && code != 0x13 &&
        (code > 64 || !(s->event_mask & (UINT64_C(1) << (code - 1))))) {
        return;
    }
    p = push(&s->events);
    if (!p || length > 255) {
        fault(s);
        return;
    }
    p->data[0] = 4;
    p->data[1] = code;
    p->data[2] = length;
    memcpy(p->data + 3, data, length);
    p->length = length + 3;
    p->actions = actions;
}

static void complete(BtTest *s, uint16_t opcode, uint8_t status,
                     const uint8_t *extra, unsigned length, bool ordinary)
{
    uint8_t data[68] = { 0 };

    data[0] = ordinary || s->command_ready;
    put16(data + 1, opcode);
    data[3] = status;
    if (length) {
        memcpy(data + 4, extra, length);
    }
    event(s, 0x0e, data, length + 4, ordinary ? ACT_COMMAND : 0);
}

static void status_event(BtTest *s, uint16_t opcode, uint8_t status)
{
    uint8_t data[4] = { status, 1, 0, 0 };

    put16(data + 2, opcode);
    event(s, 0x0f, data, sizeof(data), ACT_COMMAND);
}

void bt_test_complete(BtTest *s, uint16_t opcode, uint8_t status,
                      const uint8_t *data, unsigned length)
{
    complete(s, opcode, status, data, length, true);
}

void bt_test_status(BtTest *s, uint16_t opcode, uint8_t status)
{
    status_event(s, opcode, status);
}

void bt_test_meta(BtTest *s, const uint8_t *data, unsigned length)
{
    if (length && data[0] && data[0] <= 64 &&
        (s->le.event_mask & (UINT64_C(1) << (data[0] - 1)))) {
        event(s, 0x3e, data, length, 0);
    }
}

void bt_test_event(BtTest *s, uint8_t code, const uint8_t *data, unsigned length)
{
    event(s, code, data, length, 0);
}

void bt_test_init(BtTest *s)
{
    memset(s, 0, sizeof(*s));
    s->command_ready = true;
    s->host_mtu = BT_TEST_ACL_MTU;
    s->identifier = 1;
    s->event_mask = UINT64_C(0x00001fffffffffff);
    bt_test_le_defaults(s);
}

void bt_test_reset(BtTest *s)
{
    BtTestScenario scenario = s->scenario;
    BtTestProfile profile = s->profile;
    uint64_t commands = s->commands, acl_packets = s->acl_packets;
    uint64_t reports = s->reports, errors = s->errors, resets = s->resets;
    BtTestEntropy entropy = s->entropy;
    void *entropy_opaque = s->entropy_opaque;

    bt_test_init(s);
    s->scenario = scenario;
    s->profile = profile;
    s->commands = commands;
    s->acl_packets = acl_packets;
    s->reports = reports;
    s->errors = errors;
    s->resets = resets + 1;
    bt_test_bind_entropy(s, entropy, entropy_opaque);
}

void bt_test_bind_entropy(BtTest *s, BtTestEntropy entropy, void *opaque)
{
    s->entropy = entropy;
    s->entropy_opaque = opaque;
}

const char *bt_test_scenario_name(BtTestScenario scenario)
{
    return (unsigned)scenario < BT_TEST_SCENARIOS ? scenarios[scenario] : "invalid";
}

bool bt_test_set_scenario(BtTest *s, BtTestScenario scenario)
{
    if ((unsigned)scenario >= BT_TEST_SCENARIOS || s->linked ||
        (bt_test_profile_info(s->profile)->le &&
         scenario != BT_TEST_CONFIRM && scenario != BT_TEST_REJECT_CONNECTION &&
         !(bt_test_is_hids(s) && scenario == BT_TEST_REJECT_ENCRYPTION)) ||
        s->input_used || s->events.count || s->acl.count || s->output.length) {
        return false;
    }
    s->scenario = scenario;
    return true;
}

static bool channel_open(const BtTestChannel *c)
{
    return c->peer && c->configured_in && c->configured_out;
}

static void l2cap_out(BtTest *s, uint16_t cid, const uint8_t *data,
                      unsigned length, uint8_t actions)
{
    BtTestPacket *p;

    if (s->fault) {
        return;
    }
    p = push(&s->acl);
    if (!p || length > BT_TEST_ACL_MTU) {
        fault(s);
        return;
    }
    put16(p->data, length);
    put16(p->data + 2, cid);
    memcpy(p->data + 4, data, length);
    p->length = length + 4;
    p->actions = actions;
}

static void signal_out(BtTest *s, uint8_t code, uint8_t id,
                       const uint8_t *data, unsigned length)
{
    uint8_t packet[BT_TEST_SIGNAL_MTU];

    if (!id || length > sizeof(packet) - 4) {
        fault(s);
        return;
    }
    packet[0] = code;
    packet[1] = id;
    put16(packet + 2, length);
    if (length) {
        memcpy(packet + 4, data, length);
    }
    l2cap_out(s, 1, packet, length + 4, 0);
}

void bt_test_sdu(BtTest *s, uint16_t cid, const uint8_t *data, unsigned length)
{
    l2cap_out(s, cid, data, length, 0);
}

static void reject(BtTest *s, uint8_t id, unsigned reason,
                   uint16_t local, uint16_t remote)
{
    uint8_t data[6];

    put16(data, reason);
    put16(data + 2, reason == 1 ? BT_TEST_SIGNAL_MTU : local);
    put16(data + 4, remote);
    signal_out(s, 1, id, data, reason == 0 ? 2 : reason == 1 ? 4 : 6);
}

static void link_clear(BtTest *s)
{
    s->linked = s->authenticated = s->encrypted = s->boot = false;
    s->association = s->boot_attempts = 0;
    s->l2cap_used = s->l2cap_wanted = 0;
    s->host_pending = 0;
    s->mouse_buttons = 0;
    s->le.cccd = 0;
    memset(s->le.hid_cccd, 0, sizeof(s->le.hid_cccd));
    memset(s->le.controls_cccd, 0, sizeof(s->le.controls_cccd));
    s->le.consumer = 0;
    s->le.system = 0;
    s->le.protocol = 1;
    s->le.leds = 0;
    s->le.suspended = false;
    memset(s->l2cap, 0, sizeof(s->l2cap));
    memset(s->keyboard, 0, sizeof(s->keyboard));
    memset(s->channel, 0, sizeof(s->channel));
    memset(&s->acl, 0, sizeof(s->acl));
}

bool bt_test_disconnect(BtTest *s)
{
    const uint8_t data[] = { 0, BT_TEST_HANDLE, 0, 0x13 };

    if (!s->linked || s->fault) {
        return false;
    }
    link_clear(s);
    event(s, 5, data, sizeof(data), 0);
    return !s->fault;
}

void bt_test_auth_failure(BtTest *s)
{
    const uint8_t data[] = { 0, BT_TEST_HANDLE, 0, 5 };

    if (!s->linked || s->fault) {
        return;
    }
    /* Core Vol4 E7.8.24: authentication failure terminates the link even
     * when the ordinary Disconnection Complete event is masked. */
    link_clear(s);
    event(s, 5, data, sizeof(data), 0);
}

static void association_finish(BtTest *s, bool accepted)
{
    const uint8_t *peer_address = bt_test_profile_info(s->profile)->address;
    uint8_t pairing[7] = { 0 }, key[23] = { 0 };
    uint8_t auth[] = { 0, BT_TEST_HANDLE, 0 };

    if (s->association != 2) {
        return;
    }
    s->association = 0;
    accepted = accepted && s->scenario != BT_TEST_REJECT_AUTH;
    pairing[0] = auth[0] = accepted ? 0 : 5;
    memcpy(pairing + 1, peer_address, 6);
    event(s, 0x36, pairing, sizeof(pairing), 0);
    if (accepted) {
        /* Deliberate all-zero PUBLIC fixture, not a generated link key. */
        memcpy(key, peer_address, 6);
        key[22] = s->scenario == BT_TEST_UNAUTHENTICATED ? 4 : 5;
        event(s, 0x18, key, sizeof(key), 0);
        s->authenticated = s->scenario != BT_TEST_UNAUTHENTICATED;
    }
    event(s, 6, auth, sizeof(auth), 0);
}

static int command_length(uint16_t opcode)
{
    switch (opcode) {
    case H_RESET: case H_SUPPORTED: case H_BUFFER: return 0;
    case H_MASK: return 8;
    case H_SSP: case H_SCAN: case H_INQUIRY_MODE:
    case H_FLOW: return 1;
    case H_HOST_BUFFER: case H_REJECT: return 7;
    case H_INQUIRY: return 5;
    case H_CREATE: return 13;
    case H_AUTH: case H_KEY_SIZE: return 2;
    case H_DISCONNECT: case H_ENCRYPT: return 3;
    case H_IO_REPLY: return 9;
    case H_LINK_REPLY: return 22;
    case H_LINK_NEG: case H_PIN_NEG: case H_CONFIRM: case H_CONFIRM_NEG:
    case H_PASSKEY_NEG: case H_OOB_NEG: return 6;
    default: return -1;
    }
}

static void host_done(BtTest *s, const uint8_t *p, unsigned length)
{
    unsigned count = 0;
    bool valid = length >= 1 && length == 1u + 4u * p[0];

    if (!s->flow_control || !s->linked) {
        /* Core 7.3.38/40: no flow control, connection or local loopback. */
        return;
    }
    for (unsigned i = 0; valid && i < p[0]; i++) {
        valid = get16(p + 1 + 4 * i) == BT_TEST_HANDLE;
        count += get16(p + 3 + 4 * i);
    }
    valid = valid && count <= s->host_pending;
    if (!valid) {
        complete(s, H_HOST_DONE, 0x12, NULL, 0, false);
    } else {
        s->host_pending -= count;
        /* Core Vol 4 E 7.3.40: no normal command credit or success event. */
    }
}

static void command(BtTest *s, const uint8_t *packet)
{
    const BtTestProfileInfo *profile = bt_test_profile_info(s->profile);
    const uint8_t *peer_address = profile->address;
    uint16_t opcode = get16(packet + 1);
    const uint8_t *p = packet + 4;
    unsigned length = packet[3];
    uint8_t result[64] = { 0 };
    int expected;
    bool le_command = false;

    s->commands++;
    if (s->fault) {
        return;
    }
    if (opcode == H_HOST_DONE) {
        host_done(s, p, length);
        return;
    }
    if (!s->command_ready) {
        /* Credit violation cannot mint a new credit. */
        const uint8_t busy[] = { 0x0c, 0, packet[1], packet[2] };
        s->errors++;
        event(s, 0x0f, busy, sizeof(busy), 0);
        return;
    }
    s->command_ready = false;
    expected = command_length(opcode);
    if (profile->le) {
        switch (opcode) {
        case H_RESET: case H_MASK: case H_BUFFER: case H_FLOW:
        case H_HOST_BUFFER: case H_DISCONNECT:
            break;
        default:
            expected = bt_test_le_command_length(s, opcode);
            le_command = expected >= 0;
            break;
        }
    }
    if (expected < 0 || length != (unsigned)expected) {
        if (bt_test_is_hids(s) &&
            (opcode == 0x2019 || opcode == 0x041d)) {
            status_event(s, opcode, 0x12);
            return;
        }
        complete(s, opcode, expected < 0 ? 1 : 0x12, NULL, 0, true);
        return;
    }
    if (le_command) {
        bt_test_le_command(s, opcode, p);
        return;
    }
    switch (opcode) {
    case H_RESET: {
        /* Core 7.3.2: HCI Reset must not truncate an H4 packet in transit. */
        BtTestPacket output = s->output;
        bt_test_reset(s);
        s->output = output;
        s->output.actions = 0;
        s->command_ready = false;
        break;
    }
    case H_MASK:
        s->event_mask = 0;
        for (unsigned i = 0; i < 8; i++) {
            s->event_mask |= (uint64_t)p[i] << (8 * i);
        }
        break;
    case H_BUFFER:
        put16(result, BT_TEST_ACL_MTU);
        put16(result + 3, 1); /* One controller ACL packet, all link traffic. */
        complete(s, opcode, 0, result, 7, true);
        return;
    case H_SUPPORTED:
        /* Core Vol 4 E 6.27. Diagnostic subset, no LE/radio capabilities. */
        result[0] = 0x31; /* Inquiry, Create Connection, Disconnect. */
        result[1] = 0xae; /* Reject, Link Key +/-, PIN negative, Authentication. */
        result[2] = 0x01; /* Set Connection Encryption. */
        result[5] = 0xc0; /* Set Event Mask, Reset. */
        result[7] = 0x80; /* Write Scan Enable. */
        result[10] = 0xe0; /* Controller/Host flow control, buffer, completed. */
        result[12] = 0x80; /* Write Inquiry Mode. */
        result[14] = 0x80; /* Read Buffer Size. */
        result[17] = 0x40; /* Write Simple Pairing Mode. */
        result[18] = 0x80; /* IO Capability Request Reply. */
        result[19] = 0x8b; /* Confirmation +/-, passkey negative, OOB negative. */
        result[20] = 0x10; /* Read Encryption Key Size. */
        /* SC Host Support intentionally absent: synthetic P-192 type5 only. */
        complete(s, opcode, 0, result, sizeof(result), true);
        return;
    case H_SSP:
    case H_SCAN:
    case H_INQUIRY_MODE:
        if (opcode == H_SCAN ? p[0] > 3 : opcode == H_INQUIRY_MODE ? p[0] > 2 : p[0] > 1) {
            complete(s, opcode, 0x12, NULL, 0, true);
            return;
        }
        if (opcode == H_SSP) {
            s->ssp = p[0];
        } else if (opcode == H_INQUIRY_MODE) {
            s->inquiry_mode = p[0];
        }
        break;
    case H_HOST_BUFFER:
        /* Core 7.3.39: ignore synchronous length when its packet total is0. */
        /* HIDS accepts either setup order, but never discards live credits. */
        if ((bt_test_is_hids(s) ? s->host_pending != 0 :
             s->flow_control) || !get16(p) || !get16(p + 3) || get16(p + 5)) {
            complete(s, opcode, 0x12, NULL, 0, true);
            return;
        }
        s->host_mtu = get16(p);
        s->host_buffers = get16(p + 3);
        s->host_pending = 0;
        s->host_buffer_set = true;
        break;
    case H_FLOW:
        if (p[0] > 1 || s->linked ||
            (p[0] && !s->host_buffer_set &&
             !bt_test_is_hids(s))) {
            complete(s, opcode, 0x12, NULL, 0, true);
            return;
        }
        s->flow_control = p[0];
        break;
    case H_INQUIRY: {
        uint8_t found[255] = { 0 };
        const uint8_t done = 0;
        const char *name = profile->device_name;
        unsigned name_length = strlen(name);

        if (!p[3] || p[3] > 0x30 || p[0] != 0x33 || p[1] != 0x8b || p[2] != 0x9e) {
            status_event(s, opcode, 0x12);
            return;
        }
        status_event(s, opcode, 0);
        found[0] = 1;
        memcpy(found + 1, peer_address, 6);
        found[7] = 1;
        found[s->inquiry_mode == 0 ? 10 : 9] =
            s->profile == BT_TEST_MOUSE ? 0x80 : 0x40;
        found[s->inquiry_mode == 0 ? 11 : 10] = 0x05;
        if (s->inquiry_mode != 0) {
            found[14] = (uint8_t)-30;
        }
        if (s->inquiry_mode == 2) {
            found[15] = name_length + 1;
            found[16] = 9;
            memcpy(found + 17, name, name_length);
        }
        event(s, s->inquiry_mode == 2 ? 0x2f : s->inquiry_mode == 1 ? 0x22 : 2,
              found, s->inquiry_mode == 2 ? 255 : 15, 0);
        event(s, 1, &done, 1, 0);
        return;
    }
    case H_CREATE: {
        uint8_t connected[11] = { 0, BT_TEST_HANDLE, 0 };
        bool accepted = !s->linked && !memcmp(p, peer_address, 6);

        status_event(s, opcode, accepted ? 0 : 0x0c);
        if (!accepted) {
            return;
        }
        connected[0] = s->scenario == BT_TEST_REJECT_CONNECTION ? 4 : 0;
        memcpy(connected + 3, peer_address, 6);
        connected[9] = 1;
        s->linked = !connected[0];
        event(s, 3, connected, sizeof(connected), 0);
        return;
    }
    case H_AUTH:
        if (!s->linked || get16(p) != BT_TEST_HANDLE || !s->ssp || s->association) {
            status_event(s, opcode, 0x0c);
            return;
        }
        status_event(s, opcode, 0);
        s->association = 1;
        event(s, 0x31, peer_address, 6, 0);
        return;
    case H_IO_REPLY: {
        uint8_t challenge[10] = { 0 };

        if (s->association != 1 || memcmp(p, peer_address, 6) || p[6] > 4 || p[7] || p[8] > 5) {
            complete(s, opcode, 0x12, peer_address, 6, true);
            return;
        }
        complete(s, opcode, 0, peer_address, 6, true);
        s->association = 2;
        memcpy(challenge, peer_address, 6);
        challenge[6] = 0x40; /* Public synthetic challenge 123456. */
        challenge[7] = 0xe2;
        challenge[8] = 1;
        event(s, s->scenario == BT_TEST_PASSKEY ? 0x3b : 0x33,
              challenge, sizeof(challenge), 0);
        if (s->scenario == BT_TEST_PASSKEY) {
            association_finish(s, true);
        }
        return;
    }
    case H_CONFIRM:
    case H_CONFIRM_NEG:
        if (s->association != 2 || memcmp(p, peer_address, 6)) {
            complete(s, opcode, 0x12, peer_address, 6, true);
            return;
        }
        complete(s, opcode, 0, peer_address, 6, true);
        association_finish(s, opcode == H_CONFIRM);
        return;
    case H_ENCRYPT: {
        uint8_t encryption[] = { 0, BT_TEST_HANDLE, 0, 1 };

        if (!s->linked || get16(p) != BT_TEST_HANDLE || p[2] != 1 || !s->authenticated) {
            status_event(s, opcode, 0x0c);
            return;
        }
        status_event(s, opcode, 0);
        encryption[0] = s->scenario == BT_TEST_REJECT_ENCRYPTION ? 5 : 0;
        if (encryption[0]) {
            encryption[3] = 0;
        }
        s->encrypted = !encryption[0];
        event(s, 8, encryption, sizeof(encryption), 0);
        return;
    }
    case H_KEY_SIZE:
        put16(result, BT_TEST_HANDLE);
        result[2] = s->scenario == BT_TEST_SHORT_KEY ? 7 : 16;
        complete(s, opcode, s->encrypted && get16(p) == BT_TEST_HANDLE ? 0 : 2,
                 result, 3, true);
        return;
    case H_DISCONNECT:
        status_event(s, opcode, s->linked && get16(p) == BT_TEST_HANDLE ? 0 : 2);
        if (s->linked && get16(p) == BT_TEST_HANDLE) {
            uint8_t disconnected[] = { 0, BT_TEST_HANDLE, 0, p[2] };
            link_clear(s);
            event(s, 5, disconnected, sizeof(disconnected), 0);
        }
        return;
    case H_LINK_REPLY: case H_LINK_NEG: case H_PIN_NEG:
    case H_PASSKEY_NEG: case H_OOB_NEG:
        complete(s, opcode, 0x0c, peer_address, 6, true);
        return;
    case H_REJECT:
        status_event(s, opcode, 0x0c);
        return;
    default:
        break;
    }
    complete(s, opcode, 0, NULL, 0, true);
}

static uint8_t next_id(BtTest *s)
{
    uint8_t id = s->identifier++;

    if (!s->identifier) {
        s->identifier = 1;
    }
    return id;
}

static int local_channel(uint16_t cid)
{
    return cid == 0x40 ? 0 : cid == 0x41 ? 1 : -1;
}

static bool known_response(uint8_t code)
{
    return code == 1 || code == 3 || code == 5 || code == 7 ||
           code == 9 || code == 11 || code == 0x13 || code == 0x15 ||
           code == 0x18 || code == 0x1a;
}

static void config_request(BtTest *s, uint8_t id, const uint8_t *p, unsigned n)
{
    int index = n >= 4 ? local_channel(get16(p)) : -1;
    uint8_t reply[BT_TEST_SIGNAL_MTU - 4] = { 0 };
    unsigned result = 0, extra = 0;
    uint16_t mtu = 672;
    BtTestChannel *c;

    if (index < 0 || !s->channel[index].peer) {
        reject(s, id, 2, n >= 2 ? get16(p) : 0, 0);
        return;
    }
    c = &s->channel[index];
    put16(reply, c->peer);
    if (get16(p + 2)) {
        /* Configuration continuation is outside this bounded Basic subset. */
        put16(reply + 4, 2);
        signal_out(s, 5, id, reply, 6);
        return;
    }
    for (unsigned at = 4; at < n;) {
        unsigned type, len;
        const uint8_t *value;

        if (n - at < 2 || p[at + 1] > n - at - 2) {
            s->errors++;
            return;
        }
        type = p[at];
        len = p[at + 1];
        value = p + at + 2;
        if ((type & 0x7f) == 1 && len == 2) {
            mtu = get16(value);
            if (mtu < 48 && !result) {
                result = 1;
                reply[6] = 1;
                reply[7] = 2;
                put16(reply + 8, 48);
                extra = 4;
            }
        } else if ((type & 0x7f) == 2 && len == 2) {
            /* Flush timeout has no wall-clock/radio meaning in this fixture. */
        } else if ((type & 0x7f) == 4 && len == 9) {
            if (value[0] != 0 && !result) {
                result = 1;
                reply[6] = 4;
                reply[7] = 9;
                extra = 11; /* The proposed mode is Basic (all zeroes). */
            }
        } else if (!(type & 0x80) && !result) {
            if (len + 2 > sizeof(reply) - 6) {
                s->errors++;
                return;
            }
            result = 3;
            memcpy(reply + 6, p + at, len + 2);
            extra = len + 2;
        }
        at += len + 2;
    }
    put16(reply + 4, result);
    signal_out(s, 5, id, reply, 6 + extra);
    if (!result) {
        c->peer_mtu = mtu;
        c->configured_out = true;
    }
}

static void signaling(BtTest *s, const uint8_t *p, unsigned n)
{
    /* Validate the entire C-frame before acting on any embedded command. */
    for (unsigned at = 0; at < n;) {
        if (n - at < 4 || !p[at + 1] || get16(p + at + 2) > n - at - 4) {
            s->errors++;
            return;
        }
        at += 4 + get16(p + at + 2);
    }
    if (n > BT_TEST_SIGNAL_MTU) {
        for (unsigned at = 0; at < n; at += 4 + get16(p + at + 2)) {
            if (!known_response(p[at])) {
                reject(s, p[at + 1], 1, 0, 0);
                break;
            }
        }
        return;
    }
    for (unsigned at = 0; at < n && !s->fault;) {
        uint8_t code = p[at], id = p[at + 1];
        unsigned length = get16(p + at + 2);
        const uint8_t *v = p + at + 4;
        uint8_t reply[16] = { 0 };
        int index;

        switch (code) {
        case 2: {
            unsigned result = 0;
            uint16_t psm, peer;
            BtTestChannel *c;

            if (length != 4) {
                s->errors++;
                break;
            }
            psm = get16(v);
            peer = get16(v + 2);
            index = psm == 0x11 ? 0 : psm == 0x13 ? 1 : -1;
            if (index < 0) {
                result = 2;
            } else if (!s->encrypted || !s->authenticated) {
                result = 3;
            } else if (peer < 0x40 || s->channel[index].peer ||
                       peer == s->channel[1 - index].peer ||
                       (index == 1 && (!s->boot || !channel_open(&s->channel[0])))) {
                result = 4;
            }
            put16(reply, result ? 0 : 0x40 + index);
            put16(reply + 2, peer);
            put16(reply + 4, result);
            signal_out(s, 3, id, reply, 8);
            if (result) {
                break;
            }
            c = &s->channel[index];
            c->peer = peer;
            c->peer_mtu = 672;
            c->config_id = next_id(s);
            put16(reply, peer);
            put16(reply + 2, 0);
            reply[4] = 1;
            reply[5] = 2;
            put16(reply + 6, BT_TEST_ACL_MTU);
            signal_out(s, 4, c->config_id, reply, 8);
            break;
        }
        case 4:
            config_request(s, id, v, length);
            break;
        case 5:
            index = length >= 6 ? local_channel(get16(v)) : -1;
            if (index >= 0 && s->channel[index].peer &&
                id == s->channel[index].config_id &&
                !get16(v + 2) && !get16(v + 4)) {
                bool valid = true;
                for (unsigned pos = 6; pos < length;) {
                    if (length - pos < 2 || v[pos + 1] > length - pos - 2) {
                        valid = false;
                        break;
                    }
                    if ((v[pos] & 0x7f) == 1 &&
                        (v[pos + 1] != 2 || get16(v + pos + 2) < 48 ||
                         get16(v + pos + 2) > BT_TEST_ACL_MTU)) {
                        valid = false;
                    }
                    pos += 2 + v[pos + 1];
                }
                s->channel[index].configured_in = valid;
            }
            break;
        case 6:
            index = length == 4 ? local_channel(get16(v)) : -1;
            if (index < 0 || s->channel[index].peer != get16(v + 2)) {
                reject(s, id, 2, length >= 2 ? get16(v) : 0,
                       length >= 4 ? get16(v + 2) : 0);
            } else {
                signal_out(s, 7, id, v, 4);
                memset(&s->channel[index], 0, sizeof(s->channel[index]));
                s->boot = false;
            }
            break;
        case 8:
            signal_out(s, 9, id, v, length);
            break;
        case 10:
            if (length != 2) {
                s->errors++;
                break;
            }
            memcpy(reply, v, 2);
            put16(reply + 2, get16(v) == 2 ? 0 : 1);
            signal_out(s, 11, id, reply, get16(v) == 2 ? 8 : 4);
            break;
        default:
            if (!known_response(code)) {
                reject(s, id, 0, 0, 0);
            }
            break;
        }
        at += length + 4;
    }
}

static void l2cap_in(BtTest *s)
{
    unsigned n = get16(s->l2cap), cid = get16(s->l2cap + 2);
    const uint8_t *p = s->l2cap + 4;
    uint8_t reply = 3; /* ERR_UNSUPPORTED_REQUEST. */

    if (bt_test_profile_info(s->profile)->le) {
        if (cid == 4) {
            bt_test_att(s, p, n);
        } else if (cid == 6 && bt_test_is_hids(s) && n == 7 && p[0] == 1) {
            /* A missing fixture bond cannot turn into simulated pairing. */
            const uint8_t unsupported[] = { 5, 5 }; /* Pairing Failed / Not Supported. */
            bt_test_sdu(s, 6, unsupported, sizeof(unsupported));
        } else {
            /* No LE CoC or SMP implementation; never emulate cryptography. */
            s->errors++;
        }
        return;
    }

    if (cid == 1) {
        signaling(s, p, n);
        return;
    }
    if (cid != 0x40 || !s->encrypted || !channel_open(&s->channel[0]) ||
        n > BT_TEST_ACL_MTU || n == 0) {
        s->errors++;
        return;
    }
    if ((p[0] & 0xf0) == 0x10) {
        /* HID3.1.2.2: unsupported control operations are silently ignored.
         * This diagnostic subset has no power or virtual-cable/bond model. */
        return;
    }
    if (n == 1 && p[0] == 0x70) {
        if (s->scenario == BT_TEST_REJECT_BOOT) {
            reply = 3;
        } else if (s->scenario == BT_TEST_BUSY_BOOT && s->boot_attempts++ == 0) {
            reply = 1;
        } else {
            reply = 0;
        }
        l2cap_out(s, s->channel[0].peer, &reply, 1, reply ? 0 : ACT_BOOT);
    } else if (n == 1 && p[0] == 0x71) {
        s->boot = false;
        reply = 0;
        l2cap_out(s, s->channel[0].peer, &reply, 1, 0);
    } else if (n == 1 && p[0] == 0x60) {
        const uint8_t protocol[] = { 0xa0, s->boot ? 0 : 1 };
        l2cap_out(s, s->channel[0].peer, protocol, sizeof(protocol), 0);
    } else if (n == 2 && p[0] == 0x41 && p[1] == 1 && s->boot &&
               s->profile == BT_TEST_KEYBOARD) {
        uint8_t report[10] = { 0xa1, 1 };
        /* HID3.1.2.3: instantaneous state, without consuming queued input. */
        memcpy(report + 2, s->keyboard, sizeof(s->keyboard));
        l2cap_out(s, s->channel[0].peer, report, sizeof(report), 0);
    } else if (n == 2 && p[0] == 0x41 && p[1] == 2 && s->boot &&
               s->profile == BT_TEST_MOUSE) {
        /* Relative motion is an event; GET_REPORT reads held buttons only. */
        const uint8_t report[] = { 0xa1, 2, s->mouse_buttons, 0, 0 };
        l2cap_out(s, s->channel[0].peer, report, sizeof(report), 0);
    } else {
        l2cap_out(s, s->channel[0].peer, &reply, 1, 0);
    }
}

static void acl_in(BtTest *s, const uint8_t *p, unsigned n)
{
    uint16_t flags = get16(p + 1), length = get16(p + 3);
    unsigned boundary = (flags >> 12) & 3;
    const uint8_t completed[] = { 1, BT_TEST_HANDLE, 0, 1, 0 };

    if (!s->linked || (flags & 0xcfff) != BT_TEST_HANDLE ||
        n != length + 5u || length > BT_TEST_ACL_MTU || s->controller_pending) {
        fault(s);
        return;
    }
    s->acl_packets++;
    s->controller_pending = true;
    event(s, 0x13, completed, sizeof(completed), ACT_CONTROLLER);
    if (boundary == 0 || (boundary == 2 &&
                         !bt_test_profile_info(s->profile)->le)) {
        if (length < 4) {
            s->errors++;
            return;
        }
        s->l2cap_used = 0;
        s->l2cap_wanted = get16(p + 5) + 4u;
        if (s->l2cap_wanted > sizeof(s->l2cap)) {
            s->l2cap_wanted = 0;
            s->errors++;
            return;
        }
    } else if (boundary != 1 || !s->l2cap_wanted) {
        s->errors++;
        return;
    }
    if (length > s->l2cap_wanted - s->l2cap_used) {
        s->l2cap_used = s->l2cap_wanted = 0;
        s->errors++;
        return;
    }
    memcpy(s->l2cap + s->l2cap_used, p + 5, length);
    s->l2cap_used += length;
    if (s->l2cap_used == s->l2cap_wanted) {
        l2cap_in(s);
        memset(s->l2cap, 0, sizeof(s->l2cap));
        s->l2cap_used = s->l2cap_wanted = 0;
    }
}

void bt_test_feed(BtTest *s, const uint8_t *data, size_t length)
{
    if (s->fault) {
        return; /* Only an independent transport reset can recover lost framing. */
    }
    for (size_t at = 0; at < length; at++) {
        if (!s->input_used) {
            if (data[at] != 1 && data[at] != 2) {
                fault(s);
                return;
            }
            s->input_wanted = data[at] == 1 ? 4 : 5;
        }
        s->input[s->input_used++] = data[at];
        if ((s->input[0] == 1 && s->input_used == 4) ||
            (s->input[0] == 2 && s->input_used == 5)) {
            s->input_wanted += s->input[0] == 1 ? s->input[3] : get16(s->input + 3);
            if (s->input_wanted > sizeof(s->input)) {
                s->input_used = s->input_wanted = 0;
                fault(s);
                return; /* No byte-pattern resynchronization inside payloads. */
            }
        }
        if (s->input_used == s->input_wanted) {
            if (s->input[0] == 1) {
                command(s, s->input);
            } else if (!s->fault) {
                acl_in(s, s->input, s->input_used);
            }
            memset(s->input, 0, sizeof(s->input));
            s->input_used = s->input_wanted = 0;
            if (s->fault) {
                return;
            }
        }
    }
}

static bool next_output(BtTest *s)
{
    BtTestPacket *p;
    unsigned length;

    if (s->events.count) {
        s->output = s->events.packet[s->events.head];
        pop(&s->events);
        return true;
    }
    if (!s->acl.count || (s->flow_control &&
        ((bt_test_is_hids(s) && !s->host_buffer_set) ||
         s->host_pending == s->host_buffers))) {
        return false;
    }
    p = &s->acl.packet[s->acl.head];
    length = p->length - p->offset;
    if (length > s->host_mtu) {
        length = s->host_mtu;
    }
    if (length > BT_TEST_ACL_MTU) {
        length = BT_TEST_ACL_MTU;
    }
    s->output.data[0] = 2;
    put16(s->output.data + 1, BT_TEST_HANDLE | (p->offset ? 0x1000 : 0x2000));
    put16(s->output.data + 3, length);
    memcpy(s->output.data + 5, p->data + p->offset, length);
    s->output.length = length + 5;
    s->output.offset = 0;
    s->output.actions = 0;
    p->offset += length;
    if (s->flow_control) {
        s->host_pending++;
    }
    if (p->offset == p->length) {
        s->output.actions = p->actions;
        pop(&s->acl);
    }
    return true;
}

size_t bt_test_read(BtTest *s, uint8_t *data, size_t capacity)
{
    size_t used = 0;

    while (used < capacity) {
        size_t length;
        uint8_t actions;

        if (!s->output.length && !next_output(s)) {
            break;
        }
        length = s->output.length - s->output.offset;
        if (length > capacity - used) {
            length = capacity - used;
        }
        memcpy(data + used, s->output.data + s->output.offset, length);
        used += length;
        s->output.offset += length;
        if (s->output.offset != s->output.length) {
            break;
        }
        actions = s->output.actions;
        memset(&s->output, 0, sizeof(s->output));
        if (actions & ACT_COMMAND) {
            s->command_ready = true;
        }
        if (actions & ACT_CONTROLLER) {
            s->controller_pending = false;
        }
        if ((actions & ACT_BOOT) && !s->fault && s->linked &&
            channel_open(&s->channel[0])) {
            s->boot = true;
        }
    }
    return used;
}

bool bt_test_keys(BtTest *s, uint8_t modifiers, const uint8_t usages[6])
{
    uint8_t report[10] = { 0xa1, 1, modifiers, 0 };

    if (s->profile == BT_TEST_BLE_CONTROLS) {
        return bt_test_controls_keys(s, modifiers, usages);
    }
    if (s->profile == BT_TEST_BLE_KEYBOARD) {
        return bt_test_hids_keys(s, modifiers, usages);
    }

    if (s->profile != BT_TEST_KEYBOARD || s->fault || !s->encrypted ||
        !s->authenticated || !s->boot ||
        !channel_open(&s->channel[0]) || !channel_open(&s->channel[1]) ||
        s->acl.count == BT_TEST_QUEUE) {
        return false;
    }
    for (unsigned i = 0; i < 6; i++) {
        if (usages[i] && (usages[i] < 4 || usages[i] >= 224)) {
            return false;
        }
        for (unsigned j = 0; usages[i] && j < i; j++) {
            if (usages[i] == usages[j]) {
                return false;
            }
        }
    }
    memcpy(report + 4, usages, 6);
    l2cap_out(s, s->channel[1].peer, report, sizeof(report), 0);
    if (s->fault) {
        return false;
    }
    memcpy(s->keyboard, report + 2, sizeof(s->keyboard));
    s->reports++;
    return true;
}

bool bt_test_mouse(BtTest *s, unsigned buttons, int dx, int dy)
{
    const uint8_t report[] = { 0xa1, 2, buttons, dx, dy };

    if (s->profile != BT_TEST_MOUSE || buttons > 7 || dx < -127 || dx > 127 ||
        dy < -127 || dy > 127 || s->fault || !s->encrypted ||
        !s->authenticated || !s->boot || !channel_open(&s->channel[0]) ||
        !channel_open(&s->channel[1]) || s->acl.count == BT_TEST_QUEUE) {
        return false;
    }
    l2cap_out(s, s->channel[1].peer, report, sizeof(report), 0);
    if (s->fault) {
        return false;
    }
    s->mouse_buttons = buttons;
    s->reports++;
    return true;
}

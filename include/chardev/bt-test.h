/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef CHARDEV_BT_TEST_H
#define CHARDEV_BT_TEST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Diagnostic fixtures only: no radio, controller firmware or cryptography. */
#define BT_TEST_H4_MAX 259
#define BT_TEST_ACL_MTU 128
#define BT_TEST_SIGNAL_MTU 64
#define BT_TEST_L2CAP_MAX 672
#define BT_TEST_QUEUE 16
#define BT_TEST_HANDLE 1
#define BT_TEST_ATT_MTU 23
#define BT_TEST_DATA_MAX 20

typedef enum BtTestProfile {
    BT_TEST_KEYBOARD, /* Preserve synthetic-v1 as the default. */
    BT_TEST_MOUSE,
    BT_TEST_BLE_SENSOR,
    BT_TEST_BLE_DATA,
    BT_TEST_CLASSIC_HID,
    BT_TEST_PROFILES
} BtTestProfile;

typedef struct BtTestProfileInfo {
    const char *name, *device_name, *capabilities;
    uint8_t address[6]; /* Fixed public fixtures, never a host address. */
    bool le;
} BtTestProfileInfo;

typedef struct BtTestLe {
    uint64_t event_mask;
    uint16_t cccd;
    int16_t temperature; /* 0.01 Celsius; INT16_MIN means unknown. */
    uint8_t battery, data[BT_TEST_DATA_MAX], data_length;
    bool scan_parameters, scanning;
} BtTestLe;

typedef enum BtTestScenario {
    BT_TEST_CONFIRM,
    BT_TEST_PASSKEY,
    BT_TEST_REJECT_CONNECTION,
    BT_TEST_REJECT_AUTH,
    BT_TEST_UNAUTHENTICATED,
    BT_TEST_REJECT_ENCRYPTION,
    BT_TEST_SHORT_KEY,
    BT_TEST_REJECT_BOOT,
    BT_TEST_BUSY_BOOT,
    BT_TEST_SCENARIOS
} BtTestScenario;

typedef struct BtTestPacket {
    uint8_t data[BT_TEST_H4_MAX];
    uint16_t length, offset;
    uint8_t actions;
} BtTestPacket;

typedef struct BtTestQueue {
    BtTestPacket packet[BT_TEST_QUEUE];
    unsigned head, count;
} BtTestQueue;

typedef struct BtTestChannel {
    uint16_t peer, peer_mtu;
    uint8_t config_id;
    bool configured_in, configured_out;
} BtTestChannel;

typedef struct BtTestSdp {
    uint8_t request[128], response[1024];
    uint16_t request_length, response_length, offset, epoch;
    uint8_t operation;
    bool active;
} BtTestSdp;

typedef struct BtTest {
    BtTestQueue events, acl;
    BtTestPacket output;
    BtTestChannel channel[3]; /* Third channel is SDP, new Classic HID only. */
    BtTestSdp sdp;
    uint8_t input[BT_TEST_H4_MAX];
    uint8_t l2cap[BT_TEST_L2CAP_MAX + 4];
    uint8_t keyboard[8]; /* Current synthetic USB Boot fields, not queued data. */
    uint8_t mouse_buttons;
    uint8_t leds;
    BtTestLe le;
    size_t input_used, input_wanted, l2cap_used, l2cap_wanted;
    uint64_t event_mask;
    uint64_t commands, acl_packets, reports, errors, resets;
    uint16_t host_mtu, host_buffers, host_pending;
    uint8_t identifier, inquiry_mode, association, boot_attempts;
    BtTestScenario scenario;
    BtTestProfile profile;
    bool command_ready, controller_pending, flow_control, host_buffer_set;
    bool linked, authenticated, encrypted, boot, ssp, fault;
} BtTest;

void bt_test_init(BtTest *s);
/* Preserve scenario and aggregate counters; erase all transport/session state. */
void bt_test_reset(BtTest *s);
void bt_test_feed(BtTest *s, const uint8_t *data, size_t length);
/* Stream output. A zero return means blocked on input, UART or host credits. */
size_t bt_test_read(BtTest *s, uint8_t *data, size_t capacity);
/* Atomic enqueue of one complete synthetic usage-state report. No text input. */
bool bt_test_keys(BtTest *s, uint8_t modifiers, const uint8_t usages[6]);
bool bt_test_mouse(BtTest *s, unsigned buttons, int dx, int dy);
/* Public unencrypted GATT fixtures; no SMP, pairing or cryptography. */
bool bt_test_sensor(BtTest *s, unsigned battery, int temperature);
bool bt_test_data(BtTest *s, const uint8_t *data, size_t length);
bool bt_test_disconnect(BtTest *s);
bool bt_test_set_scenario(BtTest *s, BtTestScenario scenario);
const char *bt_test_scenario_name(BtTestScenario scenario);
const BtTestProfileInfo *bt_test_profile_info(BtTestProfile profile);
/* Switch only after independent reset with all transport state drained. */
bool bt_test_set_profile(BtTest *s, BtTestProfile profile);

#endif

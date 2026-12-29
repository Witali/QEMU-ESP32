/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef CHARDEV_BT_TEST_INTERNAL_H
#define CHARDEV_BT_TEST_INTERNAL_H

#include "chardev/bt-test.h"

static inline bool bt_test_is_hids(const BtTest *s)
{
    return s->profile == BT_TEST_BLE_KEYBOARD || s->profile == BT_TEST_BLE_CONTROLS;
}

/* Borrowed long_value, when set, points to immutable lifetime-static bytes.
 * Small dynamically assembled values remain owned by this stack record. */
typedef struct BtTestHidAttribute {
    unsigned uuid, end, length;
    uint8_t value[80];
    bool readable, encrypted;
    const uint8_t *long_value;
} BtTestHidAttribute;

#define BT_TEST_CONTROLS_LAST_HANDLE 38
bool bt_test_controls_attribute(const BtTest *s, unsigned handle,
                                BtTestHidAttribute *attribute);
unsigned bt_test_controls_write(BtTest *s, unsigned handle, const uint8_t *data,
                                unsigned length, bool response);
bool bt_test_controls_keys(BtTest *s, uint8_t modifiers, const uint8_t usages[6]);

/* Bounded queue emitters shared by the diagnostic profile implementations. */
void bt_test_complete(BtTest *s, uint16_t opcode, uint8_t status,
                      const uint8_t *data, unsigned length);
void bt_test_status(BtTest *s, uint16_t opcode, uint8_t status);
void bt_test_meta(BtTest *s, const uint8_t *data, unsigned length);
void bt_test_sdu(BtTest *s, uint16_t cid, const uint8_t *data, unsigned length);
int bt_test_le_command_length(const BtTest *s, uint16_t opcode);
void bt_test_le_command(BtTest *s, uint16_t opcode, const uint8_t *p);
void bt_test_att(BtTest *s, const uint8_t *p, unsigned length);
void bt_test_le_defaults(BtTest *s);
void bt_test_hids_att(BtTest *s, const uint8_t *p, unsigned length);
bool bt_test_hids_keys(BtTest *s, uint8_t modifiers, const uint8_t usages[6]);
void bt_test_event(BtTest *s, uint8_t code, const uint8_t *data, unsigned length);
void bt_test_auth_failure(BtTest *s);

#endif

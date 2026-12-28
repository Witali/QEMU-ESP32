/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef CHARDEV_BT_TEST_INTERNAL_H
#define CHARDEV_BT_TEST_INTERNAL_H

#include "chardev/bt-test.h"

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

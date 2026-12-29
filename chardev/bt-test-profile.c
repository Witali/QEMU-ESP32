/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef BT_TEST_STANDALONE
#include "qemu/osdep.h"
#endif
#include "chardev/bt-test.h"

/* Identities/protocol fixtures are fixed; only new HIDS LE Rand uses entropy. */
static const BtTestProfileInfo profiles[] = {
    { "keyboard", "QEMU Synthetic Boot Keyboard",
      "synthetic-v1 classic boot-keyboard synthetic-security no-radio",
      { 1, 0, 0, 0, 0, 2 }, false },
    { "mouse", "QEMU Synthetic Boot Mouse",
      "synthetic-v2 classic boot-mouse buttons3 relative-xy synthetic-security no-radio",
      { 2, 0, 0, 0, 0, 2 }, false },
    { "ble-sensor", "QEMU Sensor",
      "synthetic-v2 le att23 battery temperature public-unencrypted no-smp no-radio",
      { 3, 0, 0, 0, 0, 2 }, true },
    { "ble-data", "QEMUData",
      "synthetic-v2 le att23 data20 read write notify public-unencrypted no-smp no-radio",
      { 4, 0, 0, 0, 0, 2 }, true },
    { "ble-keyboard", "QEMU BLE Keys",
      "synthetic-v3 le att23 hids keyboard boot fixture-security qcrypto-entropy no-smp no-radio",
      { 5, 0, 0, 0, 0, 2 }, true },
    { "ble-hid-controls", "QEMU HID Ctrl",
      "synthetic-v4 le att23 hids report-only keyboard consumer16 system3 fixture-security qcrypto-entropy no-smp no-radio",
      { 6, 0, 0, 0, 0, 2 }, true },
};

const BtTestProfileInfo *bt_test_profile_info(BtTestProfile profile)
{
    return (unsigned)profile < BT_TEST_PROFILES ? &profiles[profile] : NULL;
}

bool bt_test_set_profile(BtTest *s, BtTestProfile profile)
{
    if (!bt_test_profile_info(profile) || s->fault || s->linked ||
        !s->command_ready || s->controller_pending || s->host_pending ||
        s->input_used || s->l2cap_used || s->events.count || s->acl.count ||
        s->output.length || s->le.scanning) {
        return false;
    }
    /* Changing a database/bearer is a whole-fixture reset, never a live swap. */
    if (s->profile != profile) {
        s->profile = profile;
        s->scenario = BT_TEST_CONFIRM;
        bt_test_reset(s);
    }
    return true;
}

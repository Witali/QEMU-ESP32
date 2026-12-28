/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "sdkconfig.h"
#include "pm_ble_game_diag.h"
#include "host/ble_hs.h"
#include "host/ble_store.h"
#include <stdbool.h>
#include <string.h>

#ifndef PM_BLE_EXTERNAL_HCI_DIAGNOSTIC
#error "This public store fixture belongs only to the named external-HCI diagnostic"
#endif
#if defined(CONFIG_BT_CONTROLLER_ENABLED) && CONFIG_BT_CONTROLLER_ENABLED
#error "The diagnostic must use the real controller-disabled UART host"
#endif

int pm_ble_game_diag_seed(void)
{
    /* Explicit PUBLIC synthetic fixture, identical to the qualified model.
     * No operational keys, direct NVS internals, erase, eviction or fake
     * encrypted/bonded host state. The SDK store API acquires its own lock. */
    static const uint8_t peer[6] = {5, 0, 0, 0, 0, 2};
    struct ble_store_key_sec key = {0};
    struct ble_store_value_sec value = {0}, existing = {0};
    int count = 0;
    int rc = ble_store_util_count(BLE_STORE_OBJ_TYPE_PEER_SEC, &count);
    if (rc) {
        return rc;
    }
    if (count != 0) {
        return BLE_HS_EALREADY;
    }
    key.peer_addr.type = BLE_ADDR_PUBLIC;
    memcpy(key.peer_addr.val, peer, sizeof(peer));
    rc = ble_store_read_peer_sec(&key, &existing);
    if (rc != BLE_HS_ENOENT) {
        return rc ? rc : BLE_HS_EALREADY;
    }
    value.peer_addr = key.peer_addr;
    value.key_size = 16;
    value.authenticated = 1;
    value.sc = 1;
    value.ltk_present = 1;
    for (unsigned i = 0; i < sizeof(value.ltk); ++i) {
        value.ltk[i] = 0x31 + i;
    }
    rc = ble_store_write_peer_sec(&value);
    if (rc) {
        return rc;
    }
    rc = ble_store_read_peer_sec(&key, &existing);
    if (rc) {
        return rc;
    }
    bool exact = existing.peer_addr.type == BLE_ADDR_PUBLIC &&
        !memcmp(existing.peer_addr.val, peer, sizeof(peer)) &&
        existing.key_size == 16 && existing.authenticated && existing.sc &&
        existing.ltk_present && !memcmp(existing.ltk, value.ltk, sizeof(value.ltk)) &&
        existing.ediv == 0 && existing.rand_num == 0 && !existing.irk_present &&
        !existing.csrk_present && existing.sign_counter == 0;
    return exact ? 0 : BLE_HS_EINVAL;
}

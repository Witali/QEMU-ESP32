/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef PM_BLE_GAME_DIAG_H
#define PM_BLE_GAME_DIAG_H
/* Diagnostic only: call once on the app task after genuine host READY,
 * outside ble_hs_lock and before auto-scan. Existing records are rejected. */
int pm_ble_game_diag_seed(void);
#endif

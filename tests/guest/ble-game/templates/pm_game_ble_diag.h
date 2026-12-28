/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef PM_GAME_BLE_DIAG_H
#define PM_GAME_BLE_DIAG_H
#include <stdint.h>
/* All calls belong to the existing application/engine task. No new owner,
 * timer or host callback reads engine state. No raw HID/text value is logged. */
void pm_game_ble_diag_handoff(void);
void pm_game_ble_diag_input(unsigned buttons, uint32_t keycode);
void pm_game_ble_diag_query(void);
void pm_game_ble_diag_stop(void);
#endif

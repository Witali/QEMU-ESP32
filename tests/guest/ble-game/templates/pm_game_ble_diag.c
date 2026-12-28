/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "pm_game_ble_diag.h"
#include "pm_engine.h"
#include "pm_console.h"
#include <inttypes.h>
#include <limits.h>
#include <stdbool.h>

#ifndef PM_BLE_EXTERNAL_HCI_DIAGNOSTIC
#error "Engine receipts belong only to the named external-HCI diagnostic"
#endif

static bool ready;
static unsigned previous_buttons;
static uint32_t queries, polls, active_polls, presses, releases, text_events;

static void increment(uint32_t *counter)
{
    if (*counter != UINT32_MAX) {
        ++*counter;
    }
}

void pm_game_ble_diag_handoff(void)
{
    /* Invoked after the real engine/audio load and existing input arm. */
    previous_buttons = 0;
    ready = true;
    pm_console_printf("PMBT GAME_HANDOFF v=1 external_hci=1\n");
}

void pm_game_ble_diag_input(unsigned buttons, uint32_t keycode)
{
    if (!ready) {
        return;
    }
    increment(&polls);
    if (buttons) {
        increment(&active_polls);
    }
    if (buttons & ~previous_buttons) {
        increment(&presses);
    }
    if (previous_buttons & ~buttons) {
        increment(&releases);
    }
    if (keycode) {
        increment(&text_events);
    }
    previous_buttons = buttons;
}

void pm_game_ble_diag_query(void)
{
    increment(&queries);
    /* Menu/boot queries must not access an uninitialized or released engine. */
    pm_engine_status_t state = {0};
    if (ready) {
        state = pm_engine_status();
    }
    pm_console_printf("PMBT GAME v=1 ready=%u query=%" PRIu32
        " polls=%" PRIu32 " active=%u active_polls=%" PRIu32
        " press=%" PRIu32 " release=%" PRIu32 " text_events=%" PRIu32
        " ticks=%" PRIu32 " movie=%u menu=%d section=%d ship_x=%d ship_y=%d\n",
        (unsigned)ready, queries, polls, (unsigned)(previous_buttons != 0),
        active_polls, presses, releases, text_events, state.ticks,
        (unsigned)state.movie, state.menu, state.section, state.ship_x, state.ship_y);
}

void pm_game_ble_diag_stop(void)
{
    ready = false;
    previous_buttons = 0;
}

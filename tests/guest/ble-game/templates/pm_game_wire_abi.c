/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "shots.h"

#if !defined(PM_BLE_EXTERNAL_HCI_DIAGNOSTIC) || !defined(PM_GAME_WIRE_PALETTE_TARGET_ABI)
#error "Only the explicit Original wire-palette target experiment selects this unit"
#endif
#if !PM_ENGINE_PALETTE_SHARED_MAPPED
#error "Both matched wire-palette arms require SharedMapped storage"
#endif
_Static_assert(sizeof(void *) == 4, "Xtensa32 pointers required");
_Static_assert(MAX_OF_SHOTS == 400, "Unchanged shot capacity required");
_Static_assert(sizeof(shot_struct) == 72, "Original slot; no silent Compact16 composition");
_Static_assert(_Alignof(shot_struct) == 4, "Actual Original target alignment required");
_Static_assert(sizeof(((shot_struct *)0)->curve_index) == 4, "Original index width required");
_Static_assert(((Sint32)-1) < 0, "Original index signedness required");
_Static_assert(_Generic(((shot_struct *)0)->curve_index, Sint32: 1, default: 0),
               "Exact Original index type required");
_Static_assert(sizeof(((shot_struct *)0)->is_enabled) == 1 &&
               sizeof(((shot_struct *)0)->is_blinking) == 1,
               "Original byte Boolean fields required");
#define PM_FLOAT32(field) _Static_assert(sizeof(((shot_struct *)0)->field) == 4 && \
    _Generic(((shot_struct *)0)->field, float: 1, default: 0), "Unchanged Float32 " #field)
PM_FLOAT32(angle);
PM_FLOAT32(velocity);
PM_FLOAT32(spr.xcoord);
PM_FLOAT32(spr.ycoord);
PM_FLOAT32(spr.speed);

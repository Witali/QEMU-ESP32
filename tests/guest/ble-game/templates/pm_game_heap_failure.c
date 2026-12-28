/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "pm_game_heap_failure.h"
#include "pm_heap_post_failure.h"
#include "pm_console.h"
#include "esp_heap_caps.h"
#include "sdkconfig.h"
#include <inttypes.h>

#if !defined(PM_BLE_EXTERNAL_HCI_DIAGNOSTIC) || !defined(PM_GAME_HEAP_OBSERVATION)
#error "Only the named external-HCI heap observation may select this source"
#endif
#if defined(CONFIG_SPIRAM) || defined(CONFIG_SPIRAM_USE_MALLOC)
#error "This malloc-capability proof requires the selected no-PSRAM recipe"
#endif
_Static_assert(sizeof(size_t) == 4, "Actual Xtensa32 request width required");
_Static_assert((MALLOC_CAP_DEFAULT | MALLOC_CAP_INTERNAL) == 6144,
               "Pinned SDK malloc capability contract required");

void pm_game_heap_failure(size_t requested_bytes)
{
    pm_heap_post_failure_t record;
    /* The genuine failed malloc has returned and holds no allocator lock.
     * Capture uses the SDK's normal per-heap locks. This is a racing,
     * after-return observation, not an allocator-internal atomic snapshot.
     */
    if (!pm_heap_post_failure_capture(&record, requested_bytes,
                                      MALLOC_CAP_DEFAULT | MALLOC_CAP_INTERNAL)) {
        return;
    }
    /* Snapshot completed before the existing console output takes its locks.
     * Persist only numeric sizes/capabilities; no pointer or allocation data.
     */
    pm_console_printf("PMBT HEAP_FAIL v=1 requested=%" PRIu32
        " caps=%" PRIu32 " free_after=%" PRIu32 " largest_after=%" PRIu32
        " snapshot=after_return\n", (uint32_t)record.requested_bytes,
        record.capabilities, (uint32_t)record.free_bytes_after_return,
        (uint32_t)record.largest_block_after_return);
}

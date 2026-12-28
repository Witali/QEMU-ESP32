/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "pm_heap_post_failure.h"
#include "esp_heap_caps.h"

bool pm_heap_post_failure_capture(pm_heap_post_failure_t *record,
                                  size_t requested_bytes,
                                  uint32_t capabilities)
{
    if (record == NULL || requested_bytes == 0 || capabilities == 0) {
        return false;
    }

    multi_heap_info_t info;
    heap_caps_get_info(&info, capabilities);
    *record = (pm_heap_post_failure_t) {
        .requested_bytes = requested_bytes,
        .capabilities = capabilities,
        .free_bytes_after_return = info.total_free_bytes,
        .largest_block_after_return = info.largest_free_block,
    };
    return true;
}

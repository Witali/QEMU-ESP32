/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef PM_HEAP_POST_FAILURE_H
#define PM_HEAP_POST_FAILURE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Unwired reference only. The caller owns the record and the output policy. */
typedef struct {
    size_t requested_bytes;
    uint32_t capabilities;
    size_t free_bytes_after_return;
    size_t largest_block_after_return;
} pm_heap_post_failure_t;

/* Call only from the ordinary application task after a nonzero allocation
 * returned NULL, outside allocator hooks/locks. Pass the actual allocation
 * capability mask; DEFAULT alone does not describe every malloc path.
 * The SDK takes per-heap locks internally. Other tasks may allocate between
 * the failure and these observations, or between the individual heap walks.
 * There is no logging, registration, dynamic allocation or global state here.
 */
bool pm_heap_post_failure_capture(pm_heap_post_failure_t *record,
                                  size_t requested_bytes,
                                  uint32_t capabilities);

#endif

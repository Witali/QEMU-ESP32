/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_XTENSA_ESP32_FLASH_CACHE_H
#define HW_XTENSA_ESP32_FLASH_CACHE_H

#include <stdbool.h>
#include <stdint.h>

/* esp32-approx-v1: geometry is documented; physical indexing/LRU are estimates. */
#define ESP32_FLASH_CACHE_CORES 2
#define ESP32_FLASH_CACHE_SETS 512
#define ESP32_FLASH_CACHE_WAYS 2
#define ESP32_FLASH_CACHE_LINE 32
#define ESP32_FLASH_CACHE_LIMIT 0x1000000u
#define ESP32_FLASH_CACHE_MAX_SERVICE_NS UINT64_C(1000000000)

typedef enum Esp32FlashCacheResult {
    ESP32_FLASH_CACHE_READY,
    ESP32_FLASH_CACHE_WAIT,
    ESP32_FLASH_CACHE_INVALID,
    ESP32_FLASH_CACHE_OVERFLOW,
    ESP32_FLASH_CACHE_BUSY,
} Esp32FlashCacheResult;

typedef struct Esp32FlashCacheSet {
    uint32_t line[ESP32_FLASH_CACHE_WAYS];
    uint8_t valid;
    uint8_t recent;
} Esp32FlashCacheSet;

typedef struct Esp32FlashCachePending {
    uint64_t id;
    uint64_t due_ns;
    uint32_t address;
    unsigned bytes;
    bool active;
} Esp32FlashCachePending;

typedef struct Esp32FlashCache {
    Esp32FlashCacheSet set[ESP32_FLASH_CACHE_CORES][ESP32_FLASH_CACHE_SETS];
    Esp32FlashCachePending pending[ESP32_FLASH_CACHE_CORES];
    uint64_t service_ns;
    uint64_t busy_until_ns;
    uint64_t last_ns;
    uint64_t hits[ESP32_FLASH_CACHE_CORES];
    uint64_t misses[ESP32_FLASH_CACHE_CORES];
    uint64_t wait_ns[ESP32_FLASH_CACHE_CORES];
} Esp32FlashCache;

Esp32FlashCacheResult esp32_flash_cache_init(Esp32FlashCache *s,
                                            uint64_t service_ns);
/* One blocking request per core. Stable nonzero id identifies a retry.
 * A different id after completion represents a new access, even at an alias.
 * The caller resolves applied Flash mappings and excludes faults/non-Flash.
 * Times are absolute integer virtual ns; no host clock or CPU Hz is consulted.
 */
Esp32FlashCacheResult esp32_flash_cache_access(Esp32FlashCache *s,
    unsigned core, uint64_t id, uint32_t address, unsigned bytes,
    uint64_t now_ns, uint64_t *ready_ns);
/* Discard a core's tags and pending fill, retaining counters and bus service
 * already reserved. Invalidation must not make a peer's reservation overlap.
 */
Esp32FlashCacheResult esp32_flash_cache_flush(Esp32FlashCache *s,
                                             unsigned core);

#endif

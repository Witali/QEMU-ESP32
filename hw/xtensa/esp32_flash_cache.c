/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/xtensa/esp32_flash_cache.h"

static bool hit(const Esp32FlashCacheSet *s, uint32_t line, unsigned *way)
{
    for (unsigned i = 0; i < ESP32_FLASH_CACHE_WAYS; i++) {
        if ((s->valid & (1u << i)) && s->line[i] == line) {
            *way = i;
            return true;
        }
    }
    return false;
}

static void touch(Esp32FlashCache *s, unsigned core, uint32_t line)
{
    Esp32FlashCacheSet *set = &s->set[core][line % ESP32_FLASH_CACHE_SETS];
    unsigned way;

    if (!hit(set, line, &way)) {
        way = !(set->valid & 1) ? 0 : !(set->valid & 2) ? 1 : set->recent ^ 1;
        set->line[way] = line;
        set->valid |= 1u << way;
    }
    set->recent = way;
}

static void complete(Esp32FlashCache *s, unsigned core,
                     uint32_t address, unsigned bytes)
{
    uint32_t first = address / ESP32_FLASH_CACHE_LINE;
    uint32_t last = (address + bytes - 1) / ESP32_FLASH_CACHE_LINE;

    for (uint32_t line = first; line <= last; line++) {
        touch(s, core, line);
    }
}

Esp32FlashCacheResult esp32_flash_cache_init(Esp32FlashCache *s,
                                            uint64_t service_ns)
{
    if (!s || !service_ns || service_ns > ESP32_FLASH_CACHE_MAX_SERVICE_NS) {
        return ESP32_FLASH_CACHE_INVALID;
    }
    memset(s, 0, sizeof(*s));
    s->service_ns = service_ns;
    return ESP32_FLASH_CACHE_READY;
}

Esp32FlashCacheResult esp32_flash_cache_access(Esp32FlashCache *s,
    unsigned core, uint64_t id, uint32_t address, unsigned bytes,
    uint64_t now_ns, uint64_t *ready_ns)
{
    Esp32FlashCachePending *p;
    uint32_t first, last;
    uint64_t hits = 0, misses = 0, due, start, wait;

    if (!s || !s->service_ns || !ready_ns || core >= ESP32_FLASH_CACHE_CORES ||
        !id || !bytes || bytes > 8 || address >= ESP32_FLASH_CACHE_LIMIT ||
        bytes > ESP32_FLASH_CACHE_LIMIT - address || now_ns > INT64_MAX ||
        now_ns < s->last_ns) {
        return ESP32_FLASH_CACHE_INVALID;
    }
    p = &s->pending[core];
    if (p->active) {
        bool same = p->id == id;

        if (same && (address != p->address || bytes != p->bytes)) {
            return ESP32_FLASH_CACHE_INVALID;
        }
        if (now_ns < p->due_ns) {
            if (!same) {
                return ESP32_FLASH_CACHE_BUSY;
            }
            s->last_ns = now_ns;
            *ready_ns = p->due_ns;
            return ESP32_FLASH_CACHE_WAIT;
        }
        complete(s, core, p->address, p->bytes);
        p->active = false;
        if (same) {
            s->last_ns = now_ns;
            *ready_ns = now_ns;
            return ESP32_FLASH_CACHE_READY;
        }
    }
    first = address / ESP32_FLASH_CACHE_LINE;
    last = (address + bytes - 1) / ESP32_FLASH_CACHE_LINE;
    for (uint32_t line = first; line <= last; line++) {
        unsigned way;

        if (hit(&s->set[core][line % ESP32_FLASH_CACHE_SETS], line, &way)) {
            hits++;
        } else {
            misses++;
        }
    }
    start = now_ns > s->busy_until_ns ? now_ns : s->busy_until_ns;
    if (misses && (start > INT64_MAX ||
        misses > (INT64_MAX - start) / s->service_ns)) {
        return ESP32_FLASH_CACHE_OVERFLOW;
    }
    due = misses ? start + misses * s->service_ns : now_ns;
    wait = due - now_ns;
    if (hits > UINT64_MAX - s->hits[core] ||
        misses > UINT64_MAX - s->misses[core] ||
        wait > UINT64_MAX - s->wait_ns[core]) {
        return ESP32_FLASH_CACHE_OVERFLOW;
    }
    s->hits[core] += hits;
    s->misses[core] += misses;
    s->wait_ns[core] += wait;
    s->last_ns = now_ns;
    *ready_ns = due;
    if (!misses) {
        complete(s, core, address, bytes);
        return ESP32_FLASH_CACHE_READY;
    }
    s->busy_until_ns = due;
    *p = (Esp32FlashCachePending) {
        .id = id, .due_ns = due, .address = address,
        .bytes = bytes, .active = true,
    };
    return ESP32_FLASH_CACHE_WAIT;
}

Esp32FlashCacheResult esp32_flash_cache_flush(Esp32FlashCache *s, unsigned core)
{
    if (!s || !s->service_ns || core >= ESP32_FLASH_CACHE_CORES) {
        return ESP32_FLASH_CACHE_INVALID;
    }
    memset(s->set[core], 0, sizeof(s->set[core]));
    s->pending[core].active = false;
    return ESP32_FLASH_CACHE_READY;
}

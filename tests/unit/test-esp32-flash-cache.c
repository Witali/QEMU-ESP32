/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include <stdio.h>
#include "hw/xtensa/esp32_flash_cache.h"

/* Required operations and checks stay active with NDEBUG. */
#define CHECK(c) do { if (!(c)) { \
    fprintf(stderr, "%s:%d: %s\n", __func__, __LINE__, #c); exit(1); \
} } while (0)

static Esp32FlashCache model;
static uint64_t request_id, now;

static void init(void)
{
    CHECK(esp32_flash_cache_init(&model, 100) == ESP32_FLASH_CACHE_READY);
    request_id = 0;
    now = 0;
}

static void access_line(unsigned core, uint32_t address, unsigned bytes)
{
    uint64_t ready, id = ++request_id;
    Esp32FlashCacheResult r = esp32_flash_cache_access(&model, core, id,
                                                      address, bytes, now, &ready);
    if (r == ESP32_FLASH_CACHE_WAIT) {
        now = ready;
        r = esp32_flash_cache_access(&model, core, id, address, bytes, now, &ready);
    }
    CHECK(r == ESP32_FLASH_CACHE_READY);
}

static void cold_warm(void)
{
    init();
    access_line(0, 0, 3);
    access_line(0, 0, 3);
    access_line(1, 0, 4);
    CHECK(model.misses[0] == 1 && model.hits[0] == 1);
    CHECK(model.misses[1] == 1 && now == 200);
}

static void capacity(void)
{
    init();
    for (unsigned pass = 0; pass < 2; pass++) {
        for (unsigned i = 0; i < 1024; i++) {
            access_line(0, i * 32, 4);
        }
    }
    CHECK(model.misses[0] == 1024 && model.hits[0] == 1024);
}

static void conflicts(void)
{
    const uint32_t address[] = { 0, 0x4000, 0, 0x8000, 0x4000 };
    init();
    for (unsigned i = 0; i < sizeof(address) / sizeof(address[0]); i++) {
        access_line(0, address[i], 4);
    }
    CHECK(model.misses[0] == 4 && model.hits[0] == 1 && now == 400);
}

static void split_and_alias(void)
{
    init();
    access_line(0, 31, 3);
    CHECK(model.misses[0] == 2 && now == 200);
    /* A different virtual alias is resolved to the same physical bytes. */
    access_line(0, 31, 3);
    CHECK(model.hits[0] == 2 && now == 200);
}

static void contention_and_retry(void)
{
    uint64_t ready;
    init();
    CHECK(esp32_flash_cache_access(&model, 0, 1, 0, 4, 0, &ready) ==
          ESP32_FLASH_CACHE_WAIT && ready == 100);
    CHECK(esp32_flash_cache_access(&model, 1, 2, 32, 4, 0, &ready) ==
          ESP32_FLASH_CACHE_WAIT && ready == 200);
    CHECK(esp32_flash_cache_access(&model, 0, 1, 0, 4, 50, &ready) ==
          ESP32_FLASH_CACHE_WAIT && ready == 100);
    CHECK(model.misses[0] == 1 && model.wait_ns[0] == 100);
    CHECK(esp32_flash_cache_access(&model, 0, 1, 0, 4, 100, &ready) ==
          ESP32_FLASH_CACHE_READY);
    CHECK(esp32_flash_cache_access(&model, 1, 2, 32, 4, 200, &ready) ==
          ESP32_FLASH_CACHE_READY);
    CHECK(model.misses[1] == 1 && model.wait_ns[1] == 200);
}

static void peer_hit_during_refill(void)
{
    uint64_t ready;
    init();
    access_line(1, 0, 4);
    CHECK(esp32_flash_cache_access(&model, 0, 2, 32, 4, 100, &ready) ==
          ESP32_FLASH_CACHE_WAIT && ready == 200);
    CHECK(esp32_flash_cache_access(&model, 1, 3, 0, 4, 100, &ready) ==
          ESP32_FLASH_CACHE_READY && ready == 100);
    CHECK(model.hits[1] == 1);
}

static void invalidate_pending(void)
{
    uint64_t ready;
    init();
    CHECK(esp32_flash_cache_access(&model, 0, 1, 0, 4, 0, &ready) ==
          ESP32_FLASH_CACHE_WAIT);
    CHECK(esp32_flash_cache_flush(&model, 0) == ESP32_FLASH_CACHE_READY);
    CHECK(esp32_flash_cache_access(&model, 1, 2, 0, 4, 0, &ready) ==
          ESP32_FLASH_CACHE_WAIT && ready == 200);
    CHECK(esp32_flash_cache_access(&model, 0, 3, 0, 4, 0, &ready) ==
          ESP32_FLASH_CACHE_WAIT && ready == 300);
    CHECK(model.misses[0] == 2 && model.misses[1] == 1);
}

static void new_request_after_interrupt(void)
{
    uint64_t ready;
    init();
    CHECK(esp32_flash_cache_access(&model, 0, 1, 0, 4, 0, &ready) ==
          ESP32_FLASH_CACHE_WAIT);
    /* A new instruction at the same physical address is a hit, not a retry. */
    CHECK(esp32_flash_cache_access(&model, 0, 2, 0, 4, 100, &ready) ==
          ESP32_FLASH_CACHE_READY);
    CHECK(model.misses[0] == 1 && model.hits[0] == 1);
}

static void bad_input_and_overflow(void)
{
    Esp32FlashCache before;
    uint64_t ready = 77;
    init();
    memcpy(&before, &model, sizeof(model));
    CHECK(esp32_flash_cache_access(&model, 2, 1, 0, 4, 0, &ready) ==
          ESP32_FLASH_CACHE_INVALID);
    CHECK(esp32_flash_cache_access(&model, 0, 0, 0, 4, 0, &ready) ==
          ESP32_FLASH_CACHE_INVALID);
    CHECK(esp32_flash_cache_access(&model, 0, 1, 0xffffff, 2, 0, &ready) ==
          ESP32_FLASH_CACHE_INVALID);
    CHECK(esp32_flash_cache_access(&model, 0, 1, 0, 4, INT64_MAX - 50, &ready) ==
          ESP32_FLASH_CACHE_OVERFLOW);
    CHECK(!memcmp(&before, &model, sizeof(model)) && ready == 77);
    model.misses[0] = UINT64_MAX;
    CHECK(esp32_flash_cache_access(&model, 0, 1, 0, 4, 0, &ready) ==
          ESP32_FLASH_CACHE_OVERFLOW && ready == 77);
    init();
    CHECK(esp32_flash_cache_access(&model, 0, 1, 0, 4,
                                    (uint64_t)INT64_MAX + 1, &ready) ==
          ESP32_FLASH_CACHE_INVALID);
    CHECK(esp32_flash_cache_access(&model, 0, 1, 0, 4, 10, &ready) ==
          ESP32_FLASH_CACHE_WAIT);
    CHECK(esp32_flash_cache_access(&model, 0, 2, 0, 4, 10, &ready) ==
          ESP32_FLASH_CACHE_BUSY);
    CHECK(esp32_flash_cache_access(&model, 0, 1, 32, 4, 10, &ready) ==
          ESP32_FLASH_CACHE_INVALID);
    CHECK(esp32_flash_cache_access(&model, 1, 2, 0, 4, 9, &ready) ==
          ESP32_FLASH_CACHE_INVALID);
    CHECK(esp32_flash_cache_init(&model, 0) == ESP32_FLASH_CACHE_INVALID);
    CHECK(esp32_flash_cache_init(&model, ESP32_FLASH_CACHE_MAX_SERVICE_NS + 1) ==
          ESP32_FLASH_CACHE_INVALID);
}

int main(void)
{
    void (*const tests[])(void) = {
        cold_warm, capacity, conflicts, split_and_alias, contention_and_retry,
        peer_hit_during_refill, invalidate_pending, new_request_after_interrupt,
        bad_input_and_overflow,
    };
    unsigned count = sizeof(tests) / sizeof(tests[0]);

    printf("1..%u\n", count);
    for (unsigned i = 0; i < count; i++) {
        tests[i]();
        printf("ok %u\n", i + 1);
    }
    return 0;
}

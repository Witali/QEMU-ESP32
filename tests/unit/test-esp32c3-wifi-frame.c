/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Test the production constructors with exact allocation accounting. */
#include "qemu/osdep.h"
#include "qemu/timer.h"
#include "hw/net/esp32c3_wifi_frame.h"

static unsigned live_frames, checks;

#define CHECK(condition) do { \
    checks++; \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

static void *frame_alloc(size_t size)
{
    void *frame = malloc(size);
    CHECK(frame != NULL);
    live_frames++;
    return frame;
}

static void frame_free(void *frame)
{
    if (frame) {
        CHECK(live_frames > 0);
        live_frames--;
        free(frame);
    }
}

int64_t qemu_clock_get_ns(QEMUClockType type)
{
    return 0;
}

/* Only model allocations are counted; production sources are not rewritten. */
#define malloc frame_alloc
#define free frame_free
#include "../../hw/net/esp32c3_wifi_frame.c"
#undef free
#undef malloc

static void test_data(Esp32C3WifiState *s)
{
    const size_t sizes[] = {14, 60, 1514, 1518, 2309, 2310};
    uint8_t ethernet[2318];
    const uint8_t snap[] = {0xaa, 0xaa, 3, 0, 0, 0};
    mac80211_frame *frame;

    memset(ethernet, 0x5a, sizeof(ethernet));
    ethernet[12] = 8;
    ethernet[13] = 0;
    for (size_t i = 0; i < ARRAY_SIZE(sizes); i++) {
        size_t size = sizes[i];
        frame = Esp32_WLAN_create_data_packet(s, ethernet, size);
        CHECK(frame != NULL && live_frames == 1);
        CHECK(frame->frame_control.type == IEEE80211_TYPE_DATA);
        CHECK(frame->frame_length == 24 + 8 + size - 14);
        CHECK(!memcmp(frame->data_and_fcs, snap, sizeof(snap)));
        CHECK(!memcmp(frame->data_and_fcs + 6, ethernet + 12, size - 12));
        insertCRC(frame);
        CHECK(frame->frame_length == 24 + 8 + size - 14 + 4);
        CHECK(!memcmp((uint8_t *)frame + frame->frame_length - 4,
                      (uint8_t[4]){0}, 4));
        frame_free(frame);
    }
    /* Invalid lengths must return before reading even a header or allocating. */
    const size_t rejected[] = {0, 13, 2311, SIZE_MAX};
    for (size_t i = 0; i < ARRAY_SIZE(rejected); i++) {
        frame = Esp32_WLAN_create_data_packet(s, NULL, rejected[i]);
        CHECK(frame == NULL && live_frames == 0);
    }
}

static void test_action(void)
{
    const size_t sizes[] = {18, 19, 1518, 2321, 2322};
    uint8_t ethernet[2322];
    mac80211_frame *frame;

    memset(ethernet, 0x5a, sizeof(ethernet));
    for (size_t i = 0; i < ARRAY_SIZE(sizes); i++) {
        size_t size = sizes[i];
        frame = Esp32_WLAN_create_action_packet(ethernet, size);
        CHECK(frame != NULL && live_frames == 1);
        CHECK(frame->frame_control.type == IEEE80211_TYPE_MGT);
        CHECK(frame->frame_control.sub_type == IEEE80211_TYPE_MGT_SUBTYPE_ACTION);
        CHECK(frame->frame_length == 24 + size - 14 - 4);
        CHECK(!memcmp(frame->data_and_fcs, ethernet + 14, size - 14 - 4));
        insertCRC(frame);
        CHECK(frame->frame_length == 24 + size - 14);
        frame_free(frame);
    }
    const size_t rejected[] = {0, 17, 2323, SIZE_MAX};
    for (size_t i = 0; i < ARRAY_SIZE(rejected); i++) {
        frame = Esp32_WLAN_create_action_packet(NULL, rejected[i]);
        CHECK(frame == NULL && live_frames == 0);
    }
}

int main(void)
{
    for (unsigned c2 = 0; c2 < 2; c2++) {
        Esp32C3WifiState state = {0};
        state.c2_layout = c2;
        state.wlan = &state.station;
        test_data(&state);
        test_action();
        CHECK(live_frames == 0);
        printf("%s frame constructors passed\n", c2 ? "ESP32-C2" : "ESP32-C3");
    }
    printf("%u always-on checks passed\n", checks);
    return EXIT_SUCCESS;
}

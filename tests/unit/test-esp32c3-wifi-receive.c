/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Exact receive ownership checks; real DMA is covered by the qtest suite. */
int frame_constructor_tests(void);
#define main frame_constructor_tests
#include "test-esp32c3-wifi-frame.c"
#undef main
#include "qemu/guest-random.h"

static Esp32C3WifiState *active_wifi;
static unsigned delivered, ack_status, scheduled;

void *qemu_get_nic_opaque(NetClientState *nc)
{
    return active_wifi;
}

NetClientState *qemu_get_queue(NICState *nic)
{
    return NULL;
}

ssize_t qemu_send_packet(NetClientState *nc, const uint8_t *buf, int size)
{
    return size;
}

void qemu_guest_getrandom_nofail(void *buf, size_t len)
{
    memset(buf, 0, len);
}

void timer_mod(QEMUTimer *timer, int64_t deadline)
{
    scheduled++;
}

void timer_mod_anticipate(QEMUTimer *timer, int64_t deadline)
{
    scheduled++;
}

void timer_del(QEMUTimer *timer)
{
}

void timer_init_full(QEMUTimer *timer, QEMUTimerListGroup *group,
                     QEMUClockType type, int scale, int attributes,
                     QEMUTimerCB *cb, void *opaque)
{
    CHECK(false); /* Machine setup belongs to the qtest regression. */
}

const char *object_get_typename(const Object *object)
{
    CHECK(false);
    return NULL;
}

NICState *qemu_new_nic(NetClientInfo *info, NICConf *conf, const char *model,
                       const char *name, MemReentrancyGuard *guard, void *opaque)
{
    CHECK(false);
    return NULL;
}

void qemu_format_nic_info_str(NetClientState *nc, uint8_t mac[6])
{
    CHECK(false);
}

int esp32c3_wifi_channel(Esp32C3WifiState *s)
{
    return s->channel;
}

void esp32c3_wifi_set_packet_status(Esp32C3WifiState *s, uint32_t status)
{
    ack_status = status;
}

void Esp32_WLAN_frame_delivered(Esp32C3WifiState *s)
{
    delivered++;
}

void Esp32_sendFrame(Esp32C3WifiState *s, mac80211_frame *frame,
                     int length, int signal_strength)
{
    CHECK(length == frame->frame_length);
    delivered++;
}

/* Include the production receive routine, queue and reset paths. Only frame
 * frees are redirected, matching new_frame's test-only allocation hook. */
#define free frame_free
#include "../../hw/net/esp32c3_wifi_ap.c"
#undef free

static void prepare(Esp32C3WifiState *s, bool c2)
{
    memset(s, 0, sizeof(*s));
    s->c2_layout = c2;
    s->station_ap_online = true;
    s->queue_limit = 64;
    esp32_wifi_reset_interfaces(s);
    memcpy(s->station.macaddr, (uint8_t[]){2, 0, 0, 0, 0, 1}, 6);
    active_wifi = s;
    delivered = ack_status = scheduled = 0;
}

static void test_receive(bool c2)
{
    Esp32C3WifiState s;
    uint8_t packet[26];
    ssize_t result;

    /* Each filter is checked separately for action and ACK input. There is
     * no traffic flood or host-memory measurement: count exact ownership. */
    for (unsigned kind = 0; kind < 2; kind++) {
        for (unsigned filter = 0; filter < 4; filter++) {
            prepare(&s, c2);
            memset(packet, 0x5a, sizeof(packet));
            memcpy(packet, s.station.macaddr, 6);
            packet[12] = 0xa0;
            packet[13] = kind ? 0x1d : 0x0d;
            if (filter == 0) {
                packet[12] |= 1; /* Other channel. */
            } else if (filter == 1) {
                memcpy(packet + 6, s.station.macaddr, 6);
            } else if (filter == 2) {
                packet[0] = 4; /* Another destination. */
            }
            result = Esp32_WLAN_receive(NULL, packet, sizeof(packet));
            CHECK(result == (filter == 3 ? (ssize_t)sizeof(packet) : -1));
            CHECK(live_frames == (filter == 3 && !kind ? 1 : 0));
            CHECK(s.inject_queue_size == (filter == 3 && !kind ? 1 : 0));
            if (kind && filter == 3) {
                CHECK(ack_status == ESP32C3_RADIO_PHYA_ACK);
                CHECK(scheduled > 0);
            }
            Esp32_WLAN_reset_ap(&s);
            CHECK(live_frames == 0 && s.inject_queue == NULL);
            CHECK(s.ethernet_tx_queue == NULL);
        }
    }

    for (unsigned action = 0; action < 2; action++) {
        prepare(&s, c2);
        memset(packet, 0x5a, sizeof(packet));
        memset(packet, 255, 6);
        packet[12] = action ? 0xa0 : 8;
        packet[13] = action ? 0x0d : 0;
        result = Esp32_WLAN_receive(NULL, packet, sizeof(packet));
        CHECK(result == sizeof(packet));
        CHECK(live_frames == 1 && s.inject_queue_size == 1);
        if (c2) {
            Esp32_WLAN_inject_timer(&s);
            CHECK(delivered == 0 && live_frames == 1);
            CHECK(s.inject_queue_size == 1);
        }
        s.rx_desc = 1;
        Esp32_WLAN_inject_timer(&s);
        CHECK(delivered == 1 && live_frames == 0);
        CHECK(s.inject_queue == NULL && s.inject_queue_size == 0);
        Esp32_WLAN_reset_ap(&s);
        CHECK(live_frames == 0);
    }

    for (unsigned action = 0; action < 2; action++) {
        prepare(&s, c2);
        s.link_down = true;
        memset(packet, 0x5a, sizeof(packet));
        memcpy(packet, s.station.macaddr, 6);
        packet[12] = action ? 0xa0 : 8;
        packet[13] = action ? 0x0d : 0;
        result = Esp32_WLAN_receive(NULL, packet, sizeof(packet));
        CHECK(result == sizeof(packet));
        CHECK(live_frames == 0 && s.inject_queue == NULL);
        Esp32_WLAN_reset_ap(&s);
        CHECK(live_frames == 0);
    }
}

int main(void)
{
    int result = frame_constructor_tests();
    CHECK(result == EXIT_SUCCESS);
    test_receive(false);
    test_receive(true);
    printf("C2/C3 receive ownership: %u always-on checks passed\n", checks);
    return EXIT_SUCCESS;
}

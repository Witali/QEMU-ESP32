/* Diagnostic driver for the immutable firmware's real NimBLE/HOGP input.
 * Only fixed public synthetic store records and aggregate receipts are used.
 * This is not an SMP, cipher, physical keyboard or radio interoperability test.
 */
#include <stdio.h>
#include <string.h>
#include "sdkconfig.h"
#include "driver/uart.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "host/ble_hs.h"
#include "host/ble_store.h"
#include "pm_mini_transport.h"
#include "pm_ble_game.h"

static const uint8_t fixture_peer[6] = {5, 0, 0, 0, 0, 2};
#ifdef CONFIG_PM_BLE_FIXTURE_COMPATIBLE
#define FIXTURE_POLICY_NAME "Compatible"
#else
#define FIXTURE_POLICY_NAME "Strict"
#endif
static bool configured;
static unsigned presses, releases, modifiers;
static unsigned query;
static bool was_down, was_modifier, healthy;

static uint32_t now_ms(void) { return (uint32_t)(esp_timer_get_time() / 1000); }

static int fixture(unsigned which, bool restore)
{
#ifdef CONFIG_PM_BLE_FIXTURE_COMPATIBLE
    /* The old deliberately inconsistent SC/keysize15 negative is not a valid
     * legacy low-keysize fixture. Do not relabel it as a Compatible positive. */
    if (which == 4) return BLE_HS_EINVAL;
#endif
    struct ble_store_key_sec key = {0};
    struct ble_store_value_sec value = {0}, existing;
    key.peer_addr.type = BLE_ADDR_PUBLIC;
    memcpy(key.peer_addr.val, fixture_peer, sizeof(fixture_peer));
    value.peer_addr = key.peer_addr;
    value.key_size = which == 4 ? 15 : 16;
    value.authenticated = which != 3;
    value.sc = 1;
    value.ltk_present = 1;
    /* Explicit PUBLIC test fixture. No operational or user-supplied keys. */
    for (unsigned i = 0; i < sizeof(value.ltk); ++i) value.ltk[i] = 0x31 + i;
    if (which == 2) value.ltk[0] ^= 1;
    int rc = ble_store_read_peer_sec(&key, &existing);
    if (restore) {
        /* Explicit read-only persistence witness, never repair an unknown bond. */
        if (rc) return rc;
        bool exact = existing.peer_addr.type == BLE_ADDR_PUBLIC &&
            !memcmp(existing.peer_addr.val, fixture_peer, sizeof(fixture_peer)) &&
            existing.key_size == 16 && existing.authenticated && existing.sc &&
            existing.ltk_present && !memcmp(existing.ltk, value.ltk, sizeof(value.ltk)) &&
            existing.ediv == 0 && existing.rand_num == 0 && !existing.irk_present &&
            !existing.csrk_present && existing.sign_counter == 0;
        return exact ? 0 : BLE_HS_EINVAL;
    }
    /* Fresh cases reject every existing record. Never overwrite or delete it. */
    if (rc != BLE_HS_ENOENT) return rc ? rc : BLE_HS_EALREADY;
    if (which == 1) return 0; /* The missing-record negative. */
    return ble_store_write_peer_sec(&value);
}

static void receipt(const mb_host_t *host)
{
    printf("BLE-GUEST phase=%s error=%u peers=%u reports=%lu bad=%lu press=%u release=%u modifier=%u healthy=%u held=%u held_modifier=%u query=%u\n",
           mb_phase_name(host->phase), (unsigned)host->error,
           (unsigned)host->peer_count, (unsigned long)host->reports,
           (unsigned long)host->bad_reports, presses, releases, modifiers,
           healthy, was_down, was_modifier, query);
    fflush(stdout);
}

void app_main(void)
{
    esp_log_level_set("*", ESP_LOG_NONE);
    /* This immutable firmware tag logs numeric link results only. */
    esp_log_level_set("PM_BLE", ESP_LOG_INFO);
    setvbuf(stdout, NULL, _IONBF, 0);
    uart_config_t console = {
        .baud_rate = 115200, .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE, .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE, .source_clk = UART_SCLK_DEFAULT,
    };
    esp_err_t rc = uart_param_config(UART_NUM_0, &console);
    if (rc == ESP_OK) rc = uart_driver_install(UART_NUM_0, 256, 0, 0, NULL, 0);
    if (rc != ESP_OK) { printf("BLE-GUEST console-error=%d\n", rc); return; }
    pm_mini_transport_init(now_ms());
    rc = pm_mini_transport_start();
    printf("BLE-GUEST transport=nimble-uart2 synthetic-store-only start=%d policy=%s\n", rc, FIXTURE_POLICY_NAME);
    if (rc != ESP_OK) return;
    unsigned previous = ~0u;
    for (;;) {
        pm_mini_transport_poll();
        mb_host_t *host = pm_mini_transport_host();
        kb_snapshot_t input = pm_ble_game_take();
        healthy = input.healthy;
        bool down = kb_down(&input.held, 4);
        bool modifier = kb_down(&input.held, 0xe1);
        if (input.healthy && down && !was_down) ++presses;
        if (input.healthy && !down && was_down) ++releases;
        if (input.healthy && modifier && !was_modifier) ++modifiers;
        was_down = down; was_modifier = modifier;
        if (previous != (unsigned)host->phase) {
            previous = host->phase; receipt(host);
        }
        uint8_t command;
        if (uart_read_bytes(UART_NUM_0, &command, 1, 0) == 1) {
            if (command >= '0' && command <= '4' && !configured && host->phase == MB_READY) {
                int stored = fixture(command - '0', false);
                configured = stored == 0;
                printf("BLE-GUEST fixture=%u result=%d\n", command - '0', stored);
            } else if (command == 'r' && !configured && host->phase == MB_READY) {
                int stored = fixture(0, true);
                configured = stored == 0;
                printf("BLE-GUEST restore=%d\n", stored);
            } else if (command == 's' && configured) {
                printf("BLE-GUEST scan=%u\n", mb_scan(host, now_ms()));
            } else if (command == 'c' && configured && host->phase == MB_SELECT) {
                unsigned selected = host->peer_count;
                for (unsigned i = 0; i < host->peer_count; ++i) {
                    if (!memcmp(host->peers[i].address, fixture_peer, sizeof(fixture_peer))) selected = i;
                }
                printf("BLE-GUEST connect=%u\n", selected < host->peer_count && mb_connect(host, selected, now_ms()));
            } else if (command == 'd') {
                printf("BLE-GUEST disconnect=%u\n", mb_disconnect(host, now_ms()));
            } else if (command == 'q') { ++query; receipt(host); }
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

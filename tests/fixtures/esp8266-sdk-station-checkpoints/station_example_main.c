/* WiFi station Example

   This example code is in the Public Domain (or CC0 licensed, at your option.)

   Unless required by applicable law or agreed to in writing, this
   software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
   CONDITIONS OF ANY KIND, either express or implied.
*/
#include <string.h>
#include <stdio.h>
#include <stdint.h>
#include "freertos/FreeRTOS.h"
#include "driver/uart.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_system.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "esp_wifi.h"
#include "nvs.h"
#include "nvs_flash.h"

#include "lwip/err.h"
#include "lwip/sys.h"

/* The examples use WiFi configuration that you can set via project configuration menu

   If you'd rather not, just change the below entries to strings with
   the config you want - ie #define EXAMPLE_WIFI_SSID "mywifissid"
*/
#define EXAMPLE_ESP_WIFI_SSID      CONFIG_ESP_WIFI_SSID
#define EXAMPLE_ESP_WIFI_PASS      CONFIG_ESP_WIFI_PASSWORD
#define EXAMPLE_ESP_MAXIMUM_RETRY  CONFIG_ESP_MAXIMUM_RETRY

/* Diagnostic derivative: SDK/library code is unchanged. These are raw
 * SDK-context words, not established analog/RF register specifications.
 * Base checkpoint reads use already modeled words. The unmodeled RF5A0 read
 * is only after actual esp_wifi_start returns, never before the driver call. */
#define DIAG_RTC_CLOCK_POWER 0x60000710U
#define DIAG_SDK_RF_WORD_5E8 0x600005e8U
#define DIAG_SDK_RF_WORD_5A0 0x600005a0U
#define DIAG_CPU_SELECTOR 0x3ff00014U
#define DIAG_WDEV_COUNTER 0x3ff20c00U
#define DIAG_RECORD_LIMIT 48U
static unsigned diag_records;
static void diag_checkpoint(const char *phase, esp_err_t status, bool rf_started)
{
    taskENTER_CRITICAL();
    if (diag_records >= DIAG_RECORD_LIMIT) {
        taskEXIT_CRITICAL();
        return;
    }
    unsigned sequence = diag_records++;
    taskEXIT_CRITICAL();
    uint32_t first = *(volatile uint32_t *)DIAG_WDEV_COUNTER;
    uint32_t rtc = *(volatile uint32_t *)DIAG_RTC_CLOCK_POWER;
    uint32_t rf = *(volatile uint32_t *)DIAG_SDK_RF_WORD_5E8;
    uint32_t cpu = *(volatile uint32_t *)DIAG_CPU_SELECTOR;
    uint32_t last = *(volatile uint32_t *)DIAG_WDEV_COUNTER;
    printf("ESP8266_DIAG seq=%u phase=%s rc=%ld rtc710=%08lx rf5e8=%08lx cpu=%08lx cnt0=%08lx cnt1=%08lx\n",
           sequence, phase, (long)status, (unsigned long)rtc, (unsigned long)rf,
           (unsigned long)cpu, (unsigned long)first, (unsigned long)last);
    if (rf_started) {
        uint32_t word = *(volatile uint32_t *)DIAG_SDK_RF_WORD_5A0;
        printf("ESP8266_DIAG_RF seq=%u phase=%s rf5a0=%08lx\n", sequence, phase, (unsigned long)word);
    }
    fflush(stdout);
}

/* FreeRTOS event group to signal when we are connected*/
static EventGroupHandle_t s_wifi_event_group;

/* The event group allows multiple bits for each event, but we only care about two events:
 * - we are connected to the AP with an IP
 * - we failed to connect after the maximum amount of retries */
#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT      BIT1

static const char *TAG = "wifi station";

static int s_retry_num = 0;

static void event_handler(void* arg, esp_event_base_t event_base,
                                int32_t event_id, void* event_data)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        diag_checkpoint("event_sta_start", ESP_OK, false);
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        diag_checkpoint("event_disconnected", ESP_OK, false);
        if (s_retry_num < EXAMPLE_ESP_MAXIMUM_RETRY) {
            esp_wifi_connect();
            s_retry_num++;
            ESP_LOGI(TAG, "retry to connect to the AP");
        } else {
            xEventGroupSetBits(s_wifi_event_group, WIFI_FAIL_BIT);
        }
        ESP_LOGI(TAG,"connect to the AP fail");
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        diag_checkpoint("event_got_ip", ESP_OK, false);
        ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
        ESP_LOGI(TAG, "got ip:%s",
                 ip4addr_ntoa(&event->ip_info.ip));
        s_retry_num = 0;
        xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
    }
}

void wifi_init_sta(void)
{
    s_wifi_event_group = xEventGroupCreate();

    tcpip_adapter_init();

    diag_checkpoint("before_event_loop", ESP_OK, false);
    esp_err_t diag_event_loop = esp_event_loop_create_default();
    diag_checkpoint("after_event_loop", diag_event_loop, false);
    ESP_ERROR_CHECK(diag_event_loop);

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    diag_checkpoint("before_wifi_init", ESP_OK, false);
    esp_err_t diag_wifi_init = esp_wifi_init(&cfg);
    diag_checkpoint("after_wifi_init", diag_wifi_init, false);
    ESP_ERROR_CHECK(diag_wifi_init);
    esp_err_t diag_storage = esp_wifi_set_storage(WIFI_STORAGE_RAM);
    diag_checkpoint("ram_storage", diag_storage, false);
    ESP_ERROR_CHECK(diag_storage);

    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &event_handler, NULL));

    wifi_config_t wifi_config = {
        .sta = {
            .ssid = EXAMPLE_ESP_WIFI_SSID,
            .password = EXAMPLE_ESP_WIFI_PASS
        },
    };

    /* Setting a password implies station will connect to all security modes including WEP/WPA.
        * However these modes are deprecated and not advisable to be used. Incase your Access point
        * doesn't support WPA2, these mode can be enabled by commenting below line */

    if (strlen((char *)wifi_config.sta.password)) {
        wifi_config.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
    }

    diag_checkpoint("before_set_mode", ESP_OK, false);
    esp_err_t diag_set_mode = esp_wifi_set_mode(WIFI_MODE_STA);
    diag_checkpoint("after_set_mode", diag_set_mode, false);
    ESP_ERROR_CHECK(diag_set_mode);
    diag_checkpoint("before_set_config", ESP_OK, false);
    esp_err_t diag_set_config = esp_wifi_set_config(ESP_IF_WIFI_STA, &wifi_config);
    diag_checkpoint("after_set_config", diag_set_config, false);
    ESP_ERROR_CHECK(diag_set_config);
    diag_checkpoint("before_wifi_start", ESP_OK, false);
    esp_err_t diag_wifi_start = esp_wifi_start();
    diag_checkpoint("after_wifi_start", diag_wifi_start, (diag_wifi_start == ESP_OK));
    ESP_ERROR_CHECK(diag_wifi_start);

    ESP_LOGI(TAG, "wifi_init_sta finished.");

    /* Waiting until either the connection is established (WIFI_CONNECTED_BIT) or connection failed for the maximum
     * number of re-tries (WIFI_FAIL_BIT). The bits are set by event_handler() (see above) */
    EventBits_t bits = xEventGroupWaitBits(s_wifi_event_group,
            WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
            pdFALSE,
            pdFALSE,
            pdMS_TO_TICKS(15000));
    diag_checkpoint("wait_return", (esp_err_t)bits, true);

    /* xEventGroupWaitBits() returns the bits before the call returned, hence we can test which event actually
     * happened. */
    if (bits & WIFI_CONNECTED_BIT) {
        ESP_LOGI(TAG, "connected to ap SSID:%s password:%s",
                 EXAMPLE_ESP_WIFI_SSID, EXAMPLE_ESP_WIFI_PASS);
    } else if (bits & WIFI_FAIL_BIT) {
        ESP_LOGI(TAG, "Failed to connect to SSID:%s, password:%s",
                 EXAMPLE_ESP_WIFI_SSID, EXAMPLE_ESP_WIFI_PASS);
    } else {
        ESP_LOGW(TAG, "DIAG bounded wait expired; no connection accepted");
    }

    ESP_ERROR_CHECK(esp_event_handler_unregister(IP_EVENT, IP_EVENT_STA_GOT_IP, &event_handler));
    ESP_ERROR_CHECK(esp_event_handler_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, &event_handler));
    vEventGroupDelete(s_wifi_event_group);
}

void app_main()
{
    esp_err_t diag_uart = uart_set_baudrate(UART_NUM_0, 115200);
    ESP_ERROR_CHECK(diag_uart);
    diag_checkpoint("app_enter", ESP_OK, false);
    diag_checkpoint("before_nvs", ESP_OK, false);
    esp_err_t diag_nvs = nvs_flash_init();
    diag_checkpoint("after_nvs", diag_nvs, false);
    ESP_ERROR_CHECK(diag_nvs);

    ESP_LOGI(TAG, "ESP_WIFI_MODE_STA");
    wifi_init_sta();
    esp_err_t diag_stop = esp_wifi_stop();
    diag_checkpoint("wifi_stop", diag_stop, false);
    ESP_ERROR_CHECK(diag_stop);
    esp_err_t diag_deinit = esp_wifi_deinit();
    diag_checkpoint("wifi_deinit", diag_deinit, false);
    ESP_ERROR_CHECK(diag_deinit);
    printf("ESP8266_DIAG_COMPLETE\n");
    fflush(stdout);
}

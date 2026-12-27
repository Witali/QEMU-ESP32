/*
 * SPDX-FileCopyrightText: 2021-2026 Espressif Systems (Shanghai) CO LTD
 * SPDX-License-Identifier: Unlicense OR CC0-1.0
 *
 * Adapted from examples/bluetooth/esp_hid_host for a disposable QEMU test.
 * Real esp_hidh, discovery, SDP and HID parser; aggregate receipts only.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_bt_main.h"
#include "esp_hidh.h"
#include "esp_hid_gap.h"
#include "esp_gap_bt_api.h"
#include "driver/uart.h"
#include "nvs_flash.h"
#include "uart2_hci.h"
#include "association.h"

/* Public fixture, in Bluedroid API order. Not a physical peer address. */
static const uint8_t peer[6] = { 2, 0, 0, 0, 0, 5 };
static TestAssociation association;
static bool opened;
static unsigned inputs, releases, presses, failures;
static portMUX_TYPE state_lock = portMUX_INITIALIZER_UNLOCKED;

static void receipt(const char *phase, unsigned value)
{
    printf("HIDTEST %s=%u\n", phase, value);
    fflush(stdout);
}

/* Called by the adapted example's actual GAP callback. Approval comes from
 * the test driver's UART0 command after this receipt, never from a demo PIN
 * or automatic acceptance of an arbitrary peer. No value/address is logged. */
void hidtest_confirm_request(const uint8_t *address, uint32_t number)
{
    bool accepted_fixture = !memcmp(address, peer, sizeof(peer)) && number == 123456;
    uint32_t attempt = 0;
    uint32_t now = xTaskGetTickCount();
    portENTER_CRITICAL(&state_lock);
    if (accepted_fixture) {
        attempt = test_association_begin(&association, address, now, pdMS_TO_TICKS(10000));
    }
    if (!attempt) { failures++; }
    portEXIT_CRITICAL(&state_lock);
    if (!attempt) {
        esp_bt_gap_ssp_confirm_reply((uint8_t *)address, false);
    }
    receipt("association-pending", attempt);
}

void hidtest_association_failed(void)
{
    portENTER_CRITICAL(&state_lock);
    test_association_clear(&association);
    portEXIT_CRITICAL(&state_lock);
}

static void hidh_callback(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    esp_hidh_event_data_t *p = data;
    (void)arg;
    (void)base;
    switch (id) {
    case ESP_HIDH_START_EVENT:
        receipt("hid-start", p->start.status == ESP_OK);
        break;
    case ESP_HIDH_OPEN_EVENT:
        portENTER_CRITICAL(&state_lock);
        opened = p->open.status == ESP_OK;
        failures += !opened;
        if (!opened) { test_association_clear(&association); }
        portEXIT_CRITICAL(&state_lock);
        receipt("open", opened);
        break;
    case ESP_HIDH_INPUT_EVENT: {
        bool released = true;
        bool valid = p->input.usage == ESP_HID_USAGE_KEYBOARD &&
                     p->input.report_id == 1 && p->input.length == 8;
        if (valid) {
            for (unsigned i = 0; i < 8; i++) { released &= p->input.data[i] == 0; }
        }
        portENTER_CRITICAL(&state_lock);
        inputs++;
        if (!valid) { failures++; }
        else if (released) { releases++; }
        else { presses++; }
        unsigned count = inputs;
        portEXIT_CRITICAL(&state_lock);
        receipt("input", count);
        break;
    }
    case ESP_HIDH_CLOSE_EVENT:
        portENTER_CRITICAL(&state_lock);
        opened = false;
        test_association_clear(&association);
        portEXIT_CRITICAL(&state_lock);
        receipt("close", 1);
        ESP_ERROR_CHECK(esp_hidh_dev_free(p->close.dev));
        break;
    default:
        break;
    }
}

static void control_task(void *unused)
{
    char line[32];
    unsigned length = 0;
    bool overflow = false;
    (void)unused;
    for (;;) {
        uint8_t command;
        if (uart_read_bytes(UART_NUM_0, &command, 1, pdMS_TO_TICKS(100)) != 1) {
            continue;
        }
        if (command == '\r') { continue; }
        if (command != '\n') {
            if (length < sizeof(line) - 1) { line[length++] = command; }
            else { overflow = true; }
            continue;
        }
        line[length] = 0;
        length = 0;
        if (overflow) { overflow = false; receipt("command-error", 1); continue; }
        char operation;
        uint32_t attempt;
        if (test_association_command(line, &operation, &attempt)) {
            uint8_t address[6];
            bool active;
            uint32_t now = xTaskGetTickCount();
            portENTER_CRITICAL(&state_lock);
            active = test_association_reply(&association, attempt, now,
                                            pdMS_TO_TICKS(10000), address);
            portEXIT_CRITICAL(&state_lock);
            if (active) {
                esp_err_t result = esp_bt_gap_ssp_confirm_reply(address, operation == 'c');
                receipt("association-reply", result == ESP_OK);
            } else {
                receipt("association-reply", 0);
            }
        } else if (!strcmp(line, "s")) {
            unsigned tx, rx, errors, seen, down, up, bad;
            portENTER_CRITICAL(&state_lock);
            seen = inputs; down = presses; up = releases; bad = failures;
            portEXIT_CRITICAL(&state_lock);
            test_uart2_counts(&tx, &rx, &errors);
            printf("HIDTEST counts inputs=%u presses=%u releases=%u failures=%u tx=%u rx=%u transport-errors=%u\n",
                   seen, down, up, bad, tx, rx, errors);
            fflush(stdout);
        }
    }
}

static void hid_demo_task(void *unused)
{
    size_t count = 0;
    esp_hid_scan_result_t *results = NULL, *selected = NULL;
    (void)unused;
    esp_err_t result = esp_hid_scan(5, &count, &results);
    for (esp_hid_scan_result_t *r = results; r; r = r->next) {
        if (r->transport == ESP_HID_TRANSPORT_BT && !memcmp(r->bda, peer, 6)) {
            selected = r;
            break;
        }
    }
    receipt("scan", result == ESP_OK && count == 1 && selected != NULL);
    if (selected) {
        esp_hidh_dev_open(selected->bda, selected->transport, 0);
    }
    esp_hid_scan_results_free(results);
    vTaskDelete(NULL);
}

void app_main(void)
{
    esp_log_level_set("*", ESP_LOG_NONE);
    receipt("synthetic-controller-only", 1);
    /* The runner creates this flash from scratch. No user/physical NVS. */
    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(uart_driver_install(UART_NUM_0, 256, 0, 0, NULL, 0));
    ESP_ERROR_CHECK(esp_hid_gap_init(HIDH_BT_MODE));
    esp_hidh_config_t config = {
        .callback = hidh_callback, .event_stack_size = 4096, .callback_arg = NULL,
    };
    ESP_ERROR_CHECK(esp_hidh_init(&config));
    receipt("host-ready", 1);
    if (xTaskCreate(control_task, "fixture_control", 4096, NULL, 3, NULL) != pdPASS ||
        xTaskCreate(hid_demo_task, "hid_task", 6144, NULL, 2, NULL) != pdPASS) {
        abort();
    }
}

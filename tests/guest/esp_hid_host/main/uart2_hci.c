/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "uart2_hci.h"
#include "h4_stream.h"
#include "sdkconfig.h"
#include "driver/uart.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#if !CONFIG_BT_CONTROLLER_DISABLED || !CONFIG_IDF_TARGET_ESP32
#error This diagnostic requires the Classic ESP32 external-controller host.
#endif

#define PORT UART_NUM_2
#define LOCK_WAIT pdMS_TO_TICKS(100)
static TestH4Stream stream;
static esp_bluedroid_hci_driver_callbacks_t callbacks;
static SemaphoreHandle_t mutex, stopped;
static QueueHandle_t events;
static bool running, stop_requested, quiesced;

static bool lock(void)
{
    return mutex && xSemaphoreTake(mutex, LOCK_WAIT) == pdTRUE;
}

static void unlock(void)
{
    xSemaphoreGive(mutex);
}

static bool available(void)
{
    bool result = false;
    if (lock()) {
        result = running && !stop_requested && !stream.failed &&
                 stream.count < TEST_H4_TX_SLOTS;
        unlock();
    }
    return result;
}

static void send_packet(uint8_t *p, uint16_t n)
{
    if (!lock()) {
        /* A host callback cannot report failure: make this a terminal guest
         * error instead of silently losing a command or minting a credit. */
        abort();
    }
    if (!running || stop_requested || !test_h4_enqueue(&stream, p, n)) {
        test_h4_fail(&stream);
    }
    unlock();
}

static esp_err_t register_callbacks(
    const esp_bluedroid_hci_driver_callbacks_t *c)
{
    if (!c || !c->notify_host_recv || !c->notify_host_send_available || !lock()) {
        return ESP_ERR_INVALID_ARG;
    }
    callbacks = *c;
    unlock();
    return ESP_OK;
}

static void uart_worker(void *unused)
{
    uint8_t rx[64];
    bool finish = false;
    bool reported_rejection = false;
    (void)unused;
    while (!finish) {
        uart_event_t event;
        esp_bluedroid_hci_driver_callbacks_t cb;
        bool freed = false;
        if (!lock()) {
            abort();
        }
        unsigned waiting = uxQueueMessagesWaiting(events), drained = 0;
        test_h4_uart_events(&stream, waiting, 0, 32, false);
        while (drained < 32 && xQueueReceive(events, &event, 0) == pdTRUE) {
            drained++;
            if (event.type == UART_FIFO_OVF || event.type == UART_BUFFER_FULL ||
                event.type == UART_FRAME_ERR || event.type == UART_PARITY_ERR) {
                test_h4_fail(&stream);
            }
        }
        test_h4_uart_events(&stream, waiting, drained, 32, false);
        cb = callbacks;
        finish = stop_requested || stream.failed;
        if (!finish) {
            size_t n;
            const uint8_t *p = test_h4_pending(&stream, &n);
            if (p) {
                int written = uart_tx_chars(PORT, (const char *)p, n);
                if (written < 0 || (size_t)written > n) {
                    test_h4_fail(&stream);
                    finish = true;
                } else {
                    unsigned before = stream.count;
                    test_h4_advance(&stream, written);
                    freed = stream.count < before;
                }
            }
        }
        unlock();
        if (finish) {
            break;
        }
        if (freed && cb.notify_host_send_available) {
            cb.notify_host_send_available();
        }
        /* Registration can occur after worker creation. Retain UART bytes
         * until a real host owns the complete incoming packet. */
        int got = cb.notify_host_recv ? uart_read_bytes(PORT, rx, sizeof(rx), 0) : 0;
        for (int i = 0; i < got; i++) {
            if (!lock()) {
                abort();
            }
            int result = test_h4_receive(&stream, rx[i]);
            unlock();
            if (result < 0) {
                finish = true;
                break;
            }
            if (result == 1) {
                /* First-negative receipt only: opcode/status, never payload,
                 * identity, numeric challenge, key material or HCI snoop. */
                const uint8_t *p = stream.rx.bytes;
                if (!reported_rejection && stream.rx.length >= 7 && p[0] == 4) {
                    unsigned status = p[1] == 0x0e ? p[6] : p[1] == 0x0f ? p[3] : 0;
                    unsigned opcode = p[1] == 0x0e ? p[4] | ((unsigned)p[5] << 8) :
                                      p[5] | ((unsigned)p[6] << 8);
                    if (status) {
                        reported_rejection = true;
                        printf("HIDTEST hci-rejected-opcode=%u status=%u\n", opcode, status);
                        fflush(stdout);
                    }
                }
                /* The real HAL copies synchronously. No pointer outlives this
                 * call; the RX packet is retained until it returns. */
                if (cb.notify_host_recv(stream.rx.bytes, stream.rx.length)) {
                    if (!lock()) {
                        abort();
                    }
                    test_h4_fail(&stream);
                    unlock();
                    finish = true;
                    break;
                }
                if (!lock()) {
                    abort();
                }
                test_h4_release(&stream);
                unlock();
            }
        }
        if (got < 0) {
            if (!lock()) {
                abort();
            }
            test_h4_fail(&stream);
            unlock();
            finish = true;
        }
        vTaskDelay(1); /* Idle/short TX and shutdown always yield. */
    }
    if (!lock()) {
        abort();
    }
    running = false;
    unlock();
    xSemaphoreGive(stopped);
    vTaskDelete(NULL);
}

esp_err_t test_uart2_start(void)
{
    if (mutex) {
        return ESP_ERR_INVALID_STATE;
    }
    mutex = xSemaphoreCreateMutex();
    stopped = xSemaphoreCreateBinary();
    if (!mutex || !stopped) {
        if (mutex) { vSemaphoreDelete(mutex); }
        if (stopped) { vSemaphoreDelete(stopped); }
        mutex = stopped = NULL;
        return ESP_ERR_NO_MEM;
    }
    uart_config_t config = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    esp_err_t error = uart_driver_install(PORT, 4096, 0, 32, &events, 0);
    bool installed = error == ESP_OK;
    if (!error) { error = uart_param_config(PORT, &config); }
    if (!error) { error = uart_set_rx_full_threshold(PORT, 64); }
    if (!error) { error = uart_set_rx_timeout(PORT, 2); }
    if (!error) { error = uart_flush_input(PORT); }
    test_h4_init(&stream);
    memset(&callbacks, 0, sizeof(callbacks));
    stop_requested = false;
    quiesced = false;
    running = !error;
    if (!error && xTaskCreate(uart_worker, "synthetic_h4", 4096, NULL, 12, NULL)
        != pdPASS) {
        error = ESP_ERR_NO_MEM;
        running = false;
    }
    if (error) {
        if (installed) { uart_driver_delete(PORT); }
        vSemaphoreDelete(stopped);
        vSemaphoreDelete(mutex);
        mutex = stopped = NULL;
    }
    return error;
}

esp_err_t test_uart2_quiesce(void)
{
    TickType_t start = xTaskGetTickCount(), budget = pdMS_TO_TICKS(2000);
    if (!lock()) {
        return ESP_ERR_INVALID_STATE;
    }
    stop_requested = true;
    bool already = quiesced;
    unlock();
    if (!already) {
        TickType_t elapsed = xTaskGetTickCount() - start;
        if (elapsed >= budget || xSemaphoreTake(stopped, budget - elapsed) != pdTRUE) {
            /* One entry deadline, including mutex time; no forced deletion. */
            return ESP_ERR_TIMEOUT;
        }
    }
    /* The lifecycle owner serializes quiesce/stop/register. The producer has
     * joined; no cached callback can now race with host HAL queue destruction. */
    quiesced = true;
    memset(&callbacks, 0, sizeof(callbacks));
    return ESP_OK;
}

esp_err_t test_uart2_stop(void)
{
    esp_err_t error = test_uart2_quiesce();
    if (error) {
        return error;
    }
    error = uart_driver_delete(PORT);
    vSemaphoreDelete(stopped);
    vSemaphoreDelete(mutex);
    mutex = stopped = NULL;
    return error;
}

void test_uart2_counts(unsigned *sent, unsigned *received, unsigned *errors)
{
    if (!lock()) {
        *sent = *received = 0;
        *errors = 1;
        return;
    }
    *sent = stream.sent;
    *received = stream.received;
    *errors = stream.errors;
    unlock();
}

const esp_bluedroid_hci_driver_operations_t *test_uart2_driver(void)
{
    static const esp_bluedroid_hci_driver_operations_t ops = {
        .send = send_packet,
        .check_send_available = available,
        .register_host_callback = register_callbacks,
    };
    return &ops;
}

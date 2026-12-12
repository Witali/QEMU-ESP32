/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "esp_attr.h"
#include "esp_check.h"
#include "esp_intr_types.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "driver/uart.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "probe_config.h"

typedef struct {
    uint32_t serial, kind, core, draw;
} spi_probe_event_t;
typedef struct {
    uint32_t case_code, owner_core, expected_isr_core, owner_core_mask;
    uint32_t callback_core_mask, submitted, callbacks, api_active, api_overlaps;
    uint32_t canary_failures, owner_failures, isr_core_failures;
    uint32_t task_event_count, isr_event_count, inflight_peak;
    uint32_t setup_complete, cleanup_complete, done;
} spi_probe_state_t;
volatile spi_probe_state_t spi_probe_state;
volatile spi_probe_event_t spi_probe_task_events[64], spi_probe_isr_events[64];

typedef struct {
    uint32_t before[4];
    uint16_t pixels[PROBE_WIDTH * PROBE_STRIPE_ROWS];
    uint32_t after[4];
} stripe_t;
static DMA_ATTR stripe_t stripes[2];
static SemaphoreHandle_t color_done;
static esp_lcd_panel_handle_t panel;
static esp_lcd_panel_io_handle_t panel_io;
_Static_assert(PROBE_DRAW_COUNT == 4000 && PROBE_QUEUE_DEPTH == 3, "Frozen count/queue");

static uint32_t IRAM_ATTR load(volatile uint32_t *p) {return __atomic_load_n(p, __ATOMIC_ACQUIRE);}
static void IRAM_ATTR trace(bool isr, uint32_t kind, uint32_t draw) {
    volatile uint32_t *count = isr ? &spi_probe_state.isr_event_count : &spi_probe_state.task_event_count;
    volatile spi_probe_event_t *events = isr ? spi_probe_isr_events : spi_probe_task_events;
    uint32_t seq = load(count), index = seq % 64;
    events[index].kind = kind;events[index].core = xPortGetCoreID();events[index].draw = draw;
    __atomic_store_n(&events[index].serial, seq + 1, __ATOMIC_RELEASE);
    __atomic_store_n(count, seq + 1, __ATOMIC_RELEASE);
}
static void enter(uint32_t kind, uint32_t draw) {
    unsigned core = xPortGetCoreID();
    __atomic_fetch_or(&spi_probe_state.owner_core_mask, 1u << core, __ATOMIC_RELAXED);
    if(core != load(&spi_probe_state.owner_core)) {
        __atomic_fetch_add(&spi_probe_state.owner_failures, 1, __ATOMIC_RELAXED);assert(false);
    }
    if(__atomic_exchange_n(&spi_probe_state.api_active, 1, __ATOMIC_ACQ_REL)) {
        __atomic_fetch_add(&spi_probe_state.api_overlaps, 1, __ATOMIC_RELAXED);assert(false);
    }
    trace(false, kind, draw);
}
static void leave(uint32_t kind, uint32_t draw) {
    trace(false, kind, draw);__atomic_store_n(&spi_probe_state.api_active, 0, __ATOMIC_RELEASE);
}
static bool IRAM_ATTR on_color(esp_lcd_panel_io_handle_t io,
        esp_lcd_panel_io_event_data_t *event, void *context) {
    (void)io;(void)event;(void)context;
    unsigned core = xPortGetCoreID();
    __atomic_fetch_or(&spi_probe_state.callback_core_mask, 1u << core, __ATOMIC_RELAXED);
    if(core != load(&spi_probe_state.expected_isr_core))
        __atomic_fetch_add(&spi_probe_state.isr_core_failures, 1, __ATOMIC_RELAXED);
    uint32_t n = __atomic_add_fetch(&spi_probe_state.callbacks, 1, __ATOMIC_ACQ_REL);
    trace(true, 3, n);
    BaseType_t wake = pdFALSE;xSemaphoreGiveFromISR(color_done, &wake);return wake == pdTRUE;
}
static void canaries(unsigned slot, bool initialize) {
    for(unsigned j = 0; j < 4; ++j) {
        uint32_t a = 0x81d04b20u ^ (slot << 12) ^ j, b = ~a;
        if(initialize) {stripes[slot].before[j] = a;stripes[slot].after[j] = b;}
        else if(stripes[slot].before[j] != a || stripes[slot].after[j] != b) {
            __atomic_fetch_add(&spi_probe_state.canary_failures, 1, __ATOMIC_RELAXED);assert(false);
        }
    }
}
static void owner(void *unused) {
    (void)unused;
    printf("SPI_PROBE_START case=%c owner=%u isr=%u\n", (char)spi_probe_state.case_code,
        (unsigned)spi_probe_state.owner_core, (unsigned)spi_probe_state.expected_isr_core);fflush(stdout);
    enter(5, 0);
    color_done = xSemaphoreCreateCounting(2, 0);assert(color_done);
    spi_bus_config_t bus = {.sclk_io_num=PROBE_SCK, .mosi_io_num=PROBE_MOSI, .miso_io_num=-1,
        .quadwp_io_num=-1, .quadhd_io_num=-1,
        .max_transfer_sz=sizeof(stripes[0].pixels)+8,
        .isr_cpu_id=spi_probe_state.expected_isr_core ? ESP_INTR_CPU_AFFINITY_1 : ESP_INTR_CPU_AFFINITY_0};
    ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO));
    gpio_config_t light = {.pin_bit_mask=1ULL<<PROBE_BACKLIGHT, .mode=GPIO_MODE_OUTPUT};
    ESP_ERROR_CHECK(gpio_config(&light));ESP_ERROR_CHECK(gpio_set_level(PROBE_BACKLIGHT, 0));
    esp_lcd_panel_io_spi_config_t io = {.dc_gpio_num=PROBE_DC, .cs_gpio_num=PROBE_CS,
        .pclk_hz=PROBE_CLOCK_HZ, .lcd_cmd_bits=8, .lcd_param_bits=8,
        .spi_mode=0, .trans_queue_depth=PROBE_QUEUE_DEPTH};
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST, &io, &panel_io));
    esp_lcd_panel_io_callbacks_t callbacks = {.on_color_trans_done=on_color};
    ESP_ERROR_CHECK(esp_lcd_panel_io_register_event_callbacks(panel_io, &callbacks, NULL));
    esp_lcd_panel_dev_config_t config = {.reset_gpio_num=PROBE_RESET,
        .rgb_ele_order=LCD_RGB_ELEMENT_ORDER_RGB, .bits_per_pixel=16};
    ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(panel_io, &config, &panel));
    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel));ESP_ERROR_CHECK(esp_lcd_panel_init(panel));
    ESP_ERROR_CHECK(esp_lcd_panel_swap_xy(panel, true));
    ESP_ERROR_CHECK(esp_lcd_panel_mirror(panel, true, false));
    ESP_ERROR_CHECK(esp_lcd_panel_invert_color(panel, false));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel, true));
    ESP_ERROR_CHECK(gpio_set_level(PROBE_BACKLIGHT, 1));
    canaries(0, true);canaries(1, true);
    __atomic_store_n(&spi_probe_state.setup_complete, 1, __ATOMIC_RELEASE);leave(6, 0);
    unsigned pending = 0;
    for(unsigned i = 0; i < PROBE_DRAW_COUNT; ++i) {
        if(pending == 2) {assert(xSemaphoreTake(color_done, portMAX_DELAY) == pdTRUE);--pending;}
        unsigned slot = i % 2;canaries(slot, false);
        unsigned width = (i & 1) ? PROBE_WIDTH : 256;
        for(unsigned j = 0; j < width * PROBE_STRIPE_ROWS; ++j)
            stripes[slot].pixels[j] = (uint16_t)((i * 109u) ^ (j * 73u) ^ (j >> 3));
        enter(1, i + 1);
        uint32_t submitted = __atomic_add_fetch(&spi_probe_state.submitted, 1, __ATOMIC_ACQ_REL);
        uint32_t flight = submitted - load(&spi_probe_state.callbacks);
        if(flight > spi_probe_state.inflight_peak)spi_probe_state.inflight_peak = flight;
        unsigned y = (i & 1) ? 20 + ((i / 2) % 2) * 8 : 36 + ((i / 2) % 23) * 8;
        ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(panel, 0, y, width, y+PROBE_STRIPE_ROWS, stripes[slot].pixels));
        leave(2, i + 1);++pending;
    }
    while(pending) {assert(xSemaphoreTake(color_done, portMAX_DELAY) == pdTRUE);--pending;}
    canaries(0, false);canaries(1, false);
    enter(7, PROBE_DRAW_COUNT);
    /* Public IO deletion reaps real driver results; callback alone is not an idle fence. */
    ESP_ERROR_CHECK(esp_lcd_panel_del(panel));ESP_ERROR_CHECK(esp_lcd_panel_io_del(panel_io));
    ESP_ERROR_CHECK(spi_bus_free(SPI2_HOST));
    __atomic_store_n(&spi_probe_state.cleanup_complete, 1, __ATOMIC_RELEASE);leave(8, PROBE_DRAW_COUNT);
    assert(load(&spi_probe_state.callbacks) == PROBE_DRAW_COUNT);
    assert(!load(&spi_probe_state.isr_core_failures));
    assert(spi_probe_state.inflight_peak >= 1 && spi_probe_state.inflight_peak <= 2);
    __atomic_store_n(&spi_probe_state.done, 1, __ATOMIC_RELEASE);
    printf("SPI_PROBE_DONE {\"case_code\":%lu,\"owner_core\":%lu,\"expected_isr_core\":%lu,"
        "\"owner_core_mask\":%lu,\"callback_core_mask\":%lu,\"submitted\":%lu,\"callbacks\":%lu,"
        "\"api_active\":%lu,\"api_overlaps\":%lu,\"canary_failures\":%lu,\"owner_failures\":%lu,"
        "\"isr_core_failures\":%lu,\"task_event_count\":%lu,\"isr_event_count\":%lu,"
        "\"inflight_peak\":%lu,\"setup_complete\":%lu,\"cleanup_complete\":%lu,\"done\":%lu}\n",
        (unsigned long)spi_probe_state.case_code,(unsigned long)spi_probe_state.owner_core,
        (unsigned long)spi_probe_state.expected_isr_core,(unsigned long)spi_probe_state.owner_core_mask,
        (unsigned long)spi_probe_state.callback_core_mask,(unsigned long)spi_probe_state.submitted,
        (unsigned long)spi_probe_state.callbacks,(unsigned long)spi_probe_state.api_active,
        (unsigned long)spi_probe_state.api_overlaps,(unsigned long)spi_probe_state.canary_failures,
        (unsigned long)spi_probe_state.owner_failures,(unsigned long)spi_probe_state.isr_core_failures,
        (unsigned long)spi_probe_state.task_event_count,(unsigned long)spi_probe_state.isr_event_count,
        (unsigned long)spi_probe_state.inflight_peak,(unsigned long)spi_probe_state.setup_complete,
        (unsigned long)spi_probe_state.cleanup_complete,(unsigned long)spi_probe_state.done);
    fflush(stdout);vTaskDelete(NULL);
}
void app_main(void) {
    ESP_ERROR_CHECK(uart_driver_install(UART_NUM_0, 256, 0, 0, NULL, 0));
    printf("SPI_PROBE_SELECT A/B/C count=%u\n", (unsigned)PROBE_DRAW_COUNT);fflush(stdout);
    uint8_t c = 0;
    do {assert(uart_read_bytes(UART_NUM_0, &c, 1, portMAX_DELAY) == 1);} while(c == '\r' || c == '\n');
    if(c >= 'a' && c <= 'c')c -= 'a' - 'A';
    assert(c >= 'A' && c <= 'C');
    unsigned index = c - 'A';spi_probe_state.case_code=c;
    spi_probe_state.owner_core=probe_owner_cores[index];spi_probe_state.expected_isr_core=probe_isr_cores[index];
    assert(xTaskCreatePinnedToCore(owner, "spi_owner", 6144, NULL, 5, NULL, spi_probe_state.owner_core) == pdPASS);
}

/* Synthetic PCM and the unmodified ESP-IDF 6.1.1 synchronous DAC driver.
 * No game code, SD card, IRQ remapping, network or physical device is used.
 */
#include <assert.h>
#include <stdint.h>
#include "driver/dac_continuous.h"
#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

void app_main(void)
{
    unsigned total = 0;
    for (unsigned round = 0; round < 3; ++round) {
        dac_continuous_handle_t handle;
        const dac_continuous_config_t config = {
            .chan_mask = DAC_CHANNEL_MASK_CH1,
            .desc_num = 8, .buf_size = 512, .freq_hz = 22050,
            .clk_src = DAC_DIGI_CLK_SRC_DEFAULT,
            .chan_mode = DAC_CHANNEL_MODE_SIMUL,
        };
        ESP_ERROR_CHECK(dac_continuous_new_channels(&config, &handle));
        ESP_ERROR_CHECK(dac_continuous_enable(handle));
        for (unsigned block = 0; block < 16; ++block) {
            uint8_t pcm[315];
            for (unsigned i = 0; i < sizeof(pcm); ++i) {
                pcm[i] = ((total + i) % 32 < 16) ? 64 : 192;
            }
            size_t written = 0;
            ESP_ERROR_CHECK(dac_continuous_write(handle, pcm, sizeof(pcm),
                                                &written, 1000));
            assert(written == sizeof(pcm));
            total += written;
        }
        /* All driver/DMA/backend queues have ample time to drain. */
        vTaskDelay(pdMS_TO_TICKS(500));
        ESP_ERROR_CHECK(dac_continuous_disable(handle));
        ESP_ERROR_CHECK(dac_continuous_del_channels(handle));
        ESP_LOGI("dac_probe", "DAC_ROUND_PASS round=%u samples=%u", round, total);
    }
    ESP_LOGI("dac_probe", "DAC_FIXTURE_PASS samples=%u", total);
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

/* SPDX-License-Identifier: CC0-1.0
 * Build this optional derivative instead of station_example_main.c, together
 * with i2c_trace.c. The included prior diagnostic station body stays unchanged.
 * All four Wi-Fi operations below are genuine SDK calls, evaluated once with
 * their original arguments and return status. No additional I2C is requested.
 */
#include "esp_wifi.h"
#include "i2c_trace.h"

static esp_err_t trace_wifi_init(const wifi_init_config_t *config)
{
    esp8266_i2c_trace_phase(ESP8266_I2C_BEFORE_INIT);
    esp_err_t result = esp_wifi_init(config);
    esp8266_i2c_trace_phase(ESP8266_I2C_AFTER_INIT);
    return result;
}

static esp_err_t trace_wifi_start(void)
{
    esp8266_i2c_trace_phase(ESP8266_I2C_BEFORE_START);
    esp_err_t result = esp_wifi_start();
    esp8266_i2c_trace_phase(ESP8266_I2C_AFTER_START);
    return result;
}

static esp_err_t trace_wifi_stop(void)
{
    esp8266_i2c_trace_phase(ESP8266_I2C_BEFORE_STOP);
    esp_err_t result = esp_wifi_stop();
    esp8266_i2c_trace_phase(ESP8266_I2C_AFTER_STOP);
    return result;
}

static esp_err_t trace_wifi_deinit(void)
{
    esp_err_t result = esp_wifi_deinit();
    esp8266_i2c_trace_phase(ESP8266_I2C_AFTER_DEINIT);
    return result;
}

#define esp_wifi_init trace_wifi_init
#define esp_wifi_start trace_wifi_start
#define esp_wifi_stop trace_wifi_stop
#define esp_wifi_deinit trace_wifi_deinit
#define app_main checkpoint_station_main
#include "station_example_main.c"
#undef app_main
#undef esp_wifi_deinit
#undef esp_wifi_stop
#undef esp_wifi_start
#undef esp_wifi_init

void app_main(void)
{
    checkpoint_station_main();
    esp8266_i2c_trace_dump();
}

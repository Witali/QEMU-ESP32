/* Diagnostic derivative of the CC0/public-domain SDK station example. */
#ifndef ESP8266_STATION_I2C_TRACE_H
#define ESP8266_STATION_I2C_TRACE_H

#include <stdint.h>

enum esp8266_i2c_trace_phase {
    ESP8266_I2C_BEFORE_INIT = 1,
    ESP8266_I2C_AFTER_INIT,
    ESP8266_I2C_BEFORE_START,
    ESP8266_I2C_AFTER_START,
    ESP8266_I2C_BEFORE_STOP,
    ESP8266_I2C_AFTER_STOP,
    ESP8266_I2C_AFTER_DEINIT,
};

void esp8266_i2c_trace_phase(uint32_t phase);
void esp8266_i2c_trace_dump(void);

#endif

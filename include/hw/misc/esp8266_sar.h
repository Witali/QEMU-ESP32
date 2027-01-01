/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_MISC_ESP8266_SAR_H
#define HW_MISC_ESP8266_SAR_H

#include "hw/sysbus.h"
#include "qemu/timer.h"

#define TYPE_ESP8266_SAR "esp8266.sar"
OBJECT_DECLARE_SIMPLE_TYPE(Esp8266SarState, ESP8266_SAR)

#define ESP8266_SAR_ROM_CLEAR 0x60000d48
#define ESP8266_SAR_I2C_BASE 0x60000d00
#define ESP8266_SAR_CLOCK 0x60000d40
/* Model storage capacity, not a claim that all physical byte slots exist. */
#define ESP8266_ANALOG_MODEL_BYTE_SLOTS 32

typedef struct Esp8266AnalogHost {
    Esp8266SarState *sar;
    QEMUTimer *timer;
    uint32_t command;
    uint8_t registers[ESP8266_ANALOG_MODEL_BYTE_SLOTS];
} Esp8266AnalogHost;

struct Esp8266SarState {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    MemoryRegion i2c_mmio;
    MemoryRegion clock_mmio;
    bool allow_rom_clear;
    bool clock_approx;
    bool rf_i2c_host1_approx;
    uint32_t observed_clears;
    uint32_t reset_control;
    uint32_t clock_profile;
    uint32_t i2c_completions;
    uint32_t model_host1_completions;
    Esp8266AnalogHost hosts[3];
    /* Separate ROM host_id 1; hosts[] retains its original 0/2/4 ordering. */
    Esp8266AnalogHost rf_host1;
    bool rf_i2c_channel_approx;
    /* Host0/block0x63 backing, separate from host0's existing block0x77. */
    uint8_t rf_sdm_registers[ESP8266_ANALOG_MODEL_BYTE_SLOTS];
    /* Independent SDK/ROM reset-sequence write subset; no RF-reset claim. */
    bool rf_i2c_pll_reset_approx;
};

#endif

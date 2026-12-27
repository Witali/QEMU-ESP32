/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_RTC_ESP8266_RTC_H
#define HW_RTC_ESP8266_RTC_H

#include "hw/sysbus.h"

#define TYPE_ESP8266_RTC "esp8266.rtc"
OBJECT_DECLARE_SIMPLE_TYPE(Esp8266RtcState, ESP8266_RTC)

#define ESP8266_RTC_STATE_BASE 0x60000714
#define ESP8266_RTC_STORE_BASE 0x60000730
#define ESP8266_RTC_CONTROL_BASE 0x60000708

struct Esp8266RtcState {
    SysBusDevice parent_obj;
    MemoryRegion state_mmio;
    MemoryRegion store_mmio;
    uint32_t reset_cause;
    uint32_t wakeup_cause;
    uint32_t store[4];
    MemoryRegion control_mmio;
    uint32_t control;
};

#endif

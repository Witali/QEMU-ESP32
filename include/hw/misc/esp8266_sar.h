/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_MISC_ESP8266_SAR_H
#define HW_MISC_ESP8266_SAR_H

#include "hw/sysbus.h"

#define TYPE_ESP8266_SAR "esp8266.sar"
OBJECT_DECLARE_SIMPLE_TYPE(Esp8266SarState, ESP8266_SAR)

#define ESP8266_SAR_ROM_CLEAR 0x60000d48

struct Esp8266SarState {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    bool allow_rom_clear;
    uint32_t observed_clears;
};

#endif

/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_NVRAM_ESP8266_EFUSE_H
#define HW_NVRAM_ESP8266_EFUSE_H

#include "hw/sysbus.h"

#define TYPE_ESP8266_EFUSE "esp8266.efuse"
OBJECT_DECLARE_SIMPLE_TYPE(Esp8266EfuseState, ESP8266_EFUSE)

#define ESP8266_EFUSE_BASE 0x3ff00050

struct Esp8266EfuseState {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    uint32_t chip_id;
    uint32_t words[4];
};

#endif

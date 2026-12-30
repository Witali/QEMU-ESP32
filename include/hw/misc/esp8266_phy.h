/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_MISC_ESP8266_PHY_H
#define HW_MISC_ESP8266_PHY_H

#include "hw/sysbus.h"

#define TYPE_ESP8266_PHY_CONFIG "esp8266.phy-config"
OBJECT_DECLARE_SIMPLE_TYPE(Esp8266PhyConfigState, ESP8266_PHY_CONFIG)

#define ESP8266_PHY_CONFIG_BASE 0x60009d74
#define ESP8266_PHY_SDK_BB_SAMPLE_BASE 0x60009800

struct Esp8266PhyConfigState {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    uint32_t config;
    MemoryRegion sdk_bb_sample_mmio;
    uint32_t sdk_bb_sample;
    bool bb_sample_approx;
};

#endif

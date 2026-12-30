/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_MISC_ESP8266_PHY_H
#define HW_MISC_ESP8266_PHY_H

#include "hw/sysbus.h"

#define TYPE_ESP8266_PHY_CONFIG "esp8266.phy-config"
OBJECT_DECLARE_SIMPLE_TYPE(Esp8266PhyConfigState, ESP8266_PHY_CONFIG)

#define ESP8266_PHY_CONFIG_BASE 0x60009d74
#define ESP8266_PHY_SDK_BB_SAMPLE_BASE 0x60009800
#define ESP8266_PHY_ANT_SET_BASE 0x60009b00
#define ESP8266_PHY_ANT_FIELD_BASE 0x60009b08
#define ESP8266_PHY_ANT_SELECT_BASE 0x60009a28
#define ESP8266_PHY_ANT_WORDS 3

typedef struct Esp8266PhyAntWord {
    MemoryRegion mmio;
    Esp8266PhyConfigState *owner;
    uint32_t value;
    uint32_t accepted;
} Esp8266PhyAntWord;

struct Esp8266PhyConfigState {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    uint32_t config;
    MemoryRegion sdk_bb_sample_mmio;
    uint32_t sdk_bb_sample;
    bool bb_sample_approx;
    Esp8266PhyAntWord ant_words[ESP8266_PHY_ANT_WORDS];
    bool ant_init_approx;
};

#endif

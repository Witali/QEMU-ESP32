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
#define ESP8266_PHY_SDK_RF_INIT_WORD_BASE 0x600005e8
#define ESP8266_PHY_RF_INIT_WORD_MMIO (2 + ESP8266_PHY_ANT_WORDS)
#define ESP8266_PHY_SDK_PBUS_WORD_BASE 0x600005a0
#define ESP8266_PHY_PBUS_WORD_MMIO (ESP8266_PHY_RF_INIT_WORD_MMIO + 1)
#define ESP8266_PHY_SDK_RF_INIT_FIELD_BASE 0x60000598
#define ESP8266_PHY_RF_INIT_FIELD_MMIO (ESP8266_PHY_PBUS_WORD_MMIO + 1)
#define ESP8266_PHY_MAC_CONTROL_BASE 0x3ff20c70
#define ESP8266_PHY_MAC_CONTROL_MMIO (ESP8266_PHY_RF_INIT_FIELD_MMIO + 1)
#define ESP8266_PHY_PBUS_CONTROL_BASE 0x60000594
#define ESP8266_PHY_PBUS_CONTROL_MMIO (ESP8266_PHY_MAC_CONTROL_MMIO + 1)
#define ESP8266_PHY_PBUS_DATA_BASE 0x600005a4
#define ESP8266_PHY_PBUS_DATA_WORDS 5
#define ESP8266_PHY_PBUS_DATA_MMIO (ESP8266_PHY_PBUS_CONTROL_MMIO + 1)
#define ESP8266_PHY_DIG_RX_CONTROL_BASE 0x60009a2c
#define ESP8266_PHY_DIG_RX_TOGGLE_BASE 0x60009b60
#define ESP8266_PHY_DIG_RX_WORDS 2
#define ESP8266_PHY_DIG_RX_MMIO (ESP8266_PHY_PBUS_DATA_MMIO + 1)
#define ESP8266_PHY_RF_CHANNEL_CONTROL_BASE 0x600005c8
#define ESP8266_PHY_RF_CHANNEL_CONTROL_MMIO \
    (ESP8266_PHY_DIG_RX_MMIO + ESP8266_PHY_DIG_RX_WORDS)

typedef struct Esp8266PhyAntWord {
    MemoryRegion mmio;
    Esp8266PhyConfigState *owner;
    uint32_t value;
    uint32_t accepted;
} Esp8266PhyAntWord;

typedef struct Esp8266PhyRxWord {
    MemoryRegion mmio;
    Esp8266PhyConfigState *owner;
    uint32_t value;
    uint32_t initial;
    uint32_t writable_mask;
} Esp8266PhyRxWord;

struct Esp8266PhyConfigState {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    uint32_t config;
    MemoryRegion sdk_bb_sample_mmio;
    uint32_t sdk_bb_sample;
    bool bb_sample_approx;
    Esp8266PhyAntWord ant_words[ESP8266_PHY_ANT_WORDS];
    bool ant_init_approx;
    MemoryRegion sdk_rf_init_word_mmio;
    uint32_t sdk_rf_init_word;
    uint32_t sdk_rf_init_initial_word;
    bool rf_init_word_approx;
    MemoryRegion sdk_pbus_word_mmio;
    uint32_t sdk_pbus_word;
    uint32_t sdk_pbus_initial_word;
    bool pbus_word_approx;
    MemoryRegion sdk_rf_init_field_mmio;
    uint32_t sdk_rf_init_field_word;
    uint32_t sdk_rf_init_field_initial_word;
    bool rf_init_field_approx;
    MemoryRegion mac_phy_control_mmio;
    uint32_t sdk_mac_phy_control;
    uint32_t sdk_mac_phy_control_initial;
    bool mac_phy_control_approx;
    MemoryRegion pbus_control_mmio;
    uint32_t sdk_pbus_control;
    uint32_t sdk_pbus_control_initial;
    bool pbus_control_approx;
    MemoryRegion pbus_data_mmio;
    uint32_t sdk_pbus_data[ESP8266_PHY_PBUS_DATA_WORDS];
    uint32_t sdk_pbus_data_initial[ESP8266_PHY_PBUS_DATA_WORDS];
    bool pbus_transfer_approx;
    uint64_t model_pbus_transfer_count;
    bool dig_rx_control_approx;
    Esp8266PhyRxWord dig_rx_words[ESP8266_PHY_DIG_RX_WORDS];
    MemoryRegion rf_channel_control_mmio;
    uint32_t sdk_rf_channel_control;
    uint32_t sdk_rf_channel_control_initial;
    bool rf_channel_control_approx;
};

#endif

/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_MISC_ESP8266_IOMUX_H
#define HW_MISC_ESP8266_IOMUX_H

#include "hw/sysbus.h"

#define TYPE_ESP8266_IOMUX "esp8266.iomux"
OBJECT_DECLARE_SIMPLE_TYPE(Esp8266IomuxState, ESP8266_IOMUX)

#define ESP8266_IOMUX_BASE 0x60000800
#define ESP8266_IOMUX_SIZE 0x44

struct Esp8266IomuxState {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    uint32_t config;
    uint32_t pads[16];
    uint32_t function[16];
    qemu_irq config_changed[16];
};

uint32_t esp8266_iomux_gpio_config(Esp8266IomuxState *s, unsigned gpio);
unsigned esp8266_iomux_gpio_function(Esp8266IomuxState *s, unsigned gpio);

#endif

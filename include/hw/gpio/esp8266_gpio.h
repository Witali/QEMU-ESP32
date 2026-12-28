/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_GPIO_ESP8266_GPIO_H
#define HW_GPIO_ESP8266_GPIO_H

#include "hw/misc/esp8266_iomux.h"
#include "hw/sysbus.h"

#define TYPE_ESP8266_GPIO "esp8266.gpio"
OBJECT_DECLARE_SIMPLE_TYPE(Esp8266GpioState, ESP8266_GPIO)

#define ESP8266_GPIO_BASE 0x60000300
#define ESP8266_GPIO_SIZE 0x68

struct Esp8266GpioState {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    Esp8266IomuxState *iomux;
    qemu_irq irq;
    qemu_irq wake;
    uint32_t wake_pins;
    qemu_irq output[16];
    qemu_irq output_enable[16];
    uint32_t initial_inputs;
    uint32_t initial_input_mask;
    uint32_t external_inputs;
    uint32_t external_mask;
    uint32_t out;
    uint32_t enable;
    uint32_t status;
    uint32_t pin[16];
    uint32_t sampled;
    uint32_t strapping;
    uint32_t output_levels;
    uint32_t output_enabled;
    bool irq_asserted;
};

#endif

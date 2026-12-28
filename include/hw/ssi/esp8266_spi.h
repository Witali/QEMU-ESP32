/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_SSI_ESP8266_SPI_H
#define HW_SSI_ESP8266_SPI_H

#include "hw/ssi/ssi.h"
#include "hw/sysbus.h"

#define TYPE_ESP8266_SPI "esp8266.spi"
OBJECT_DECLARE_SIMPLE_TYPE(Esp8266SpiState, ESP8266_SPI)

#define ESP8266_SPI0_BASE 0x60000200
#define ESP8266_SPI1_BASE 0x60000100

struct Esp8266SpiState {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    SSIBus *bus;
    qemu_irq cs[3];
    qemu_irq irq;
    uint32_t reg[64];
    uint8_t connected_cs;
    bool busy;
    /* Board-only gate: enabled only for a validated writable NOR binding. */
    bool array_writable;
};

#endif

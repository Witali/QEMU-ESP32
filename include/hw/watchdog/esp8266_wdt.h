/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_WATCHDOG_ESP8266_WDT_H
#define HW_WATCHDOG_ESP8266_WDT_H

#include "hw/sysbus.h"
#include "qemu/timer.h"

#define TYPE_ESP8266_WDT "esp8266.wdt"
OBJECT_DECLARE_SIMPLE_TYPE(Esp8266WdtState, ESP8266_WDT)

#define ESP8266_WDT_BASE 0x60000900

struct Esp8266WdtState {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    QEMUTimer *timer;
    qemu_irq irq;
    qemu_irq reset_request;
    uint32_t control;
    uint32_t period[2];
    unsigned stage;
    bool clock_gated;
    int64_t remaining_ns;
};

#endif

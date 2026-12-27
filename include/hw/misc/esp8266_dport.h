/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_MISC_ESP8266_DPORT_H
#define HW_MISC_ESP8266_DPORT_H

#include "hw/clock.h"
#include "hw/sysbus.h"

#define TYPE_ESP8266_DPORT "esp8266.dport"
OBJECT_DECLARE_SIMPLE_TYPE(Esp8266DportState, ESP8266_DPORT)

#define ESP8266_DPORT_IRQ_BASE 0x3ff00000
#define ESP8266_DPORT_CLOCK_BASE 0x3ff00014
#define ESP8266_WDEV_ENABLE_BASE 0x3ff20c18

struct Esp8266DportState {
    SysBusDevice parent_obj;
    MemoryRegion irq_mmio;
    MemoryRegion clock_mmio;
    MemoryRegion wdev_mmio;
    Clock *cpu_clock;
    qemu_irq irq[3];
    uint32_t nmi_enable;
    uint32_t edge_enable;
    uint32_t clock_control;
    uint32_t wdev_enable;
    uint32_t wdev_inputs;
    bool edge_inputs[2];
    bool output_level[3];
};

#endif

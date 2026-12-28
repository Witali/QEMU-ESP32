/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_TIMER_ESP8266_WDEV_H
#define HW_TIMER_ESP8266_WDEV_H

#include "hw/sysbus.h"
#include "qemu/timer.h"

#define TYPE_ESP8266_WDEV_TIMER "esp8266.wdev-timer"
OBJECT_DECLARE_SIMPLE_TYPE(Esp8266WdevTimerState, ESP8266_WDEV_TIMER)

#define ESP8266_WDEV_COUNT 0x3ff20c00
#define ESP8266_WDEV_EVENT 0x3ff20c20
#define ESP8266_WDEV_TX_STATUS 0x3ff20c84
#define ESP8266_WDEV_TSF_BASE 0x3ff21000

struct Esp8266WdevTimerState {
    SysBusDevice parent_obj;
    MemoryRegion count_mmio;
    MemoryRegion event_mmio;
    MemoryRegion tx_status_mmio;
    MemoryRegion tsf_mmio;
    QEMUTimer *timer;
    qemu_irq irq;
    int64_t count_origin_ns;
    int64_t tsf_origin_ns;
    uint64_t tsf_base;
    uint64_t software_time;
    uint64_t target;
    uint32_t configuration;
    uint32_t timer_enable;
    uint32_t pending;
    bool fired;
    bool output_level;
};

#endif

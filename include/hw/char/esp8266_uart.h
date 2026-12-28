/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_ESP8266_UART_H
#define HW_ESP8266_UART_H

#include "chardev/char-fe.h"
#include "hw/sysbus.h"
#include "qemu/fifo8.h"
#include "qom/object.h"

#define TYPE_ESP8266_UART "esp8266.uart"
OBJECT_DECLARE_SIMPLE_TYPE(Esp8266UartState, ESP8266_UART)

struct Esp8266UartState {
    SysBusDevice parent_obj;
    MemoryRegion iomem;
    CharBackend chr;
    qemu_irq irq;
    Fifo8 rx_fifo;
    Fifo8 tx_fifo;
    uint32_t regs[0x80 / sizeof(uint32_t)];
    guint tx_watch;
    bool tx_only;
    bool trace_timestamps;
};

#endif

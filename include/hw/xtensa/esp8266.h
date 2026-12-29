/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_XTENSA_ESP8266_H
#define HW_XTENSA_ESP8266_H

#include "hw/boards.h"
#include "hw/char/esp8266_uart.h"
#include "hw/gpio/esp8266_gpio.h"
#include "hw/misc/esp8266_cache.h"
#include "hw/misc/esp8266_dport.h"
#include "hw/misc/esp8266_iomux.h"
#include "hw/misc/esp8266_phy.h"
#include "hw/misc/esp8266_sar.h"
#include "hw/misc/esp32_rng.h"
#include "hw/nvram/esp8266_efuse.h"
#include "hw/or-irq.h"
#include "hw/rtc/esp8266_rtc.h"
#include "hw/ssi/esp8266_spi.h"
#include "hw/timer/esp8266_wdev.h"
#include "hw/watchdog/esp8266_wdt.h"
#include "target/xtensa/cpu.h"

#define TYPE_ESP8266_SOC "xtensa.esp8266"
OBJECT_DECLARE_SIMPLE_TYPE(Esp8266SocState, ESP8266_SOC)

#define ESP8266_ROM_BASE  0x40000000
#define ESP8266_ROM_SIZE  0x10000
#define ESP8266_DRAM_BASE 0x3ffe8000
#define ESP8266_DRAM_SIZE 0x18000
#define ESP8266_IRAM_BASE 0x40100000
#define ESP8266_IRAM_SIZE 0x8000
#define ESP8266_UART0_BASE 0x60000000
#define ESP8266_UART1_BASE 0x60000f00
#define ESP8266_WDEV_RANDOM_BASE 0x3ff20e44

struct Esp8266SocState {
    DeviceState parent_obj;
    BusState periph_bus;
    XtensaCPU cpu;
    Clock *cpu_clk;
    Esp8266UartState uart[2];
    Esp8266CacheState cache;
    Esp8266DportState dport;
    Esp8266IomuxState iomux;
    Esp8266GpioState gpio;
    Esp8266RtcState rtc;
    Esp8266WdtState wdt;
    Esp8266WdevTimerState wdev_timer;
    Esp32RngState rng;
    Esp8266SarState sar;
    Esp8266EfuseState efuse;
    Esp8266PhyConfigState phy_config;
    Esp8266SpiState spi[2];
    OrIRQState spi_irq;
    DeviceState *flash;
    OrIRQState uart_irq;
    MemoryRegion dram;
    MemoryRegion iram;
    MemoryRegion rom;
    uint32_t entry;
    bool direct_boot;
};

#endif

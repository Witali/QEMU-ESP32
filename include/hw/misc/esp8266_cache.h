/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_MISC_ESP8266_CACHE_H
#define HW_MISC_ESP8266_CACHE_H

#include "hw/sysbus.h"

#define TYPE_ESP8266_CACHE "esp8266.cache"
OBJECT_DECLARE_SIMPLE_TYPE(Esp8266CacheState, ESP8266_CACHE)

#define ESP8266_CACHE_CTRL_BASE 0x3ff0000c
#define ESP8266_CACHE_BASE      0x40200000
#define ESP8266_CACHE_MAX_FLASH 0x800000
#define ESP8266_CACHE_ALLOC_BASE 0x3ff00024
#define ESP8266_CACHE_IRAM_BASE 0x40108000
#define ESP8266_CACHE_BANK_SIZE 0x4000

struct Esp8266CacheState {
    SysBusDevice parent_obj;
    MemoryRegion control_mmio;
    MemoryRegion storage;
    MemoryRegion window;
    BlockBackend *blk;
    uint32_t control;
    uint32_t image_size;
    MemoryRegion allocation_mmio;
    MemoryRegion iram_bank[2];
    uint32_t allocation;
    bool flash_writable;
    bool storage_as_initialized;
    AddressSpace storage_as;
    /* Borrowed backend; the NOR child owns it for the whole SoC lifetime. */
    BlockBackend *flash_blk;
};

#endif

/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_RTC_ESP8266_RTC_H
#define HW_RTC_ESP8266_RTC_H

#include "hw/sysbus.h"
#include "hw/clock.h"
#include "qemu/timer.h"

#define TYPE_ESP8266_RTC "esp8266.rtc"
OBJECT_DECLARE_SIMPLE_TYPE(Esp8266RtcState, ESP8266_RTC)

#define ESP8266_RTC_STATE_BASE 0x60000714
#define ESP8266_RTC_STORE_BASE 0x60000730
#define ESP8266_RTC_CONTROL_BASE 0x60000708
#define ESP8266_RTC_RAM_BASE 0x60001000
#define ESP8266_RTC_RAM_SIZE 0x400
#define ESP8266_RTC_ALARM 0x60000704
#define ESP8266_RTC_COUNTER 0x6000071c
#define ESP8266_RTC_GPIO_BASE 0x60000768
#define ESP8266_RTC_POWER_PROFILE_BASE 0x60000740
#define ESP8266_RTC_POWER_CONTROL_BASE 0x60000700
#define ESP8266_RTC_CLOCK_CONFIG_BASE 0x6000070c
#define ESP8266_RTC_WAKE_PAD_BASE 0x600007a8
#define ESP8266_RTC_ANALOG_CONFIG_BASE 0x60000748
#define ESP8266_RTC_PAD_TAIL_BASE 0x600007ac

/*
 * Corrected RTC interrupt bindings: some community headers swap ENABLE and
 * STATUS at 0x20/0x28. The retained ROM's ets_rtc_int_register (0x40002a40)
 * disables bits0..2 at 0x20; rtc_intr_handler (0x400029ec) reads 0x28 and
 * acknowledges those bits at 0x24. Its base literal at 0x4000115c is
 * 0x60000600, with instruction offsets 0x120/0x124/0x128 respectively.
 * Keep these source-verified addresses; do not copy the reversed labels.
 */
#define ESP8266_RTC_INT_ENABLE 0x60000720
#define ESP8266_RTC_INT_CLEAR  0x60000724
#define ESP8266_RTC_INT_STATUS 0x60000728
#define ESP8266_RTC_INT_MASK 0x7

void esp8266_rtc_watchdog_reset(Esp8266RtcState *s);

struct Esp8266RtcState {
    SysBusDevice parent_obj;
    MemoryRegion state_mmio;
    MemoryRegion store_mmio;
    uint32_t reset_cause;
    uint32_t wakeup_cause;
    uint32_t store[4];
    MemoryRegion control_mmio;
    uint32_t control;
    MemoryRegion ram_mmio;
    uint32_t ram[ESP8266_RTC_RAM_SIZE / sizeof(uint32_t)];
    MemoryRegion interrupt_mmio;
    qemu_irq irq;
    uint32_t interrupt_enable;
    uint32_t interrupt_pending;
    uint32_t event_levels;
    MemoryRegion alarm_mmio;
    MemoryRegion counter_mmio;
    Clock *rtc_clock;
    QEMUTimer *alarm_timer;
    int64_t counter_origin_ns;
    uint32_t alarm;
    uint32_t wakeup_enable;
    MemoryRegion gpio_mmio;
    qemu_irq gpio16_drive[2]; /* [0] output level, [1] output enable. */
    uint32_t gpio_out;
    uint32_t gpio_enable;
    uint32_t gpio_pad;
    bool gpio_external_level;
    bool gpio_external_driven;
    bool gpio_output_level;
    bool gpio_output_enabled;
    MemoryRegion power_profile_mmio;
    bool power_approx;
    uint32_t sleep_power_profile;
    uint32_t bb_power_profile;
    uint32_t active_sleep_profile;
    uint32_t active_bb_profile;
    bool power_sleeping;
    qemu_irq power_state[3]; /* Analog on, baseband on, sleep active. */
    MemoryRegion power_control_mmio;
    MemoryRegion clock_config_mmio;
    MemoryRegion wake_pad_mmio;
    uint32_t power_control_profile;
    uint32_t clock_wait_profile;
    uint32_t clock_power_profile;
    uint32_t active_wait_ticks;
    uint32_t clock_phase; /* Model: 0 active, 1 requested, 2 restoring. */
    QEMUTimer *clock_ready_timer;
    bool gpio_wake_level;
    uint32_t wake_event_cause;
    MemoryRegion analog_config_mmio;
    uint32_t analog_config[8];
    MemoryRegion pad_tail_mmio;
    bool alarm_prepared;
    uint32_t prepared_alarm_elapsed;
};

#endif

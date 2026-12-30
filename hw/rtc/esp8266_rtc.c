/*
 * ESP8266 always-on reset status, interrupts and retained RTC storage.
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Register addresses/fields follow official RTOS SDK rtc_register.h,
 * eagle_soc.h and reset_reason.c. Interrupt bindings follow the retained
 * ROM; see the correction note in esp8266_rtc.h. The RTC timer request is
 * timed on QEMU_CLOCK_VIRTUAL. Optional power profiles are our approximation,
 * not measured silicon behavior; see esp8266_rtc_power_update below.
 */

#include "qemu/osdep.h"
#include "hw/rtc/esp8266_rtc.h"
#include "hw/irq.h"
#include "hw/qdev-clock.h"
#include "hw/qdev-properties.h"
#include "migration/vmstate.h"
#include "qemu/bitops.h"
#include "qemu/log.h"
#include "qemu/module.h"

#define POWER_ON_RESET 1
#define WATCHDOG_RESET 4
/* The retained ROM reset-reason helper reads/modifies/clears this bit. */
#define ROM_CONTROL_FIELD BIT(21)
#define SLEEP_REQUEST BIT(20)
#define TIMER_WAKE_ENABLE BIT(3)
#define GPIO_WAKE_ENABLE BIT(2)
#define WAKE_ENABLE_MASK (TIMER_WAKE_ENABLE | GPIO_WAKE_ENABLE)
/* Model policy: completion uses bit0; the cause mirrors the source enable. */
#define WAKE_INTERRUPT BIT(0)
#define WAKE_CAUSE_MASK (0x3f << 8)
#define GPIO_PAD_SELECT BIT(0)
#define GPIO_PAD_PULLDOWN BIT(3)

/* SDK chip_v6_rf_init writes F0, then reads/ORs bit25/writes F2. */
#define SDK_RF_INIT_CLOCK_PROFILE 0xf2000000U

/*
 * APPROXIMATION, explicitly requested by the user: these are our inferred
 * profiles, NOT a specification or a verified implementation of ESP8266
 * analog hardware. SDK bb_on/bb_off pass 0/4 to 0x744; deep-sleep preparation
 * writes 0xffffffff/0x20 to 0x740/744. An older recipe uses 0xfff at 0x740.
 * We do not claim these constants describe independent hardware bit fields.
 *
 * Our policy: writes prepare a profile. A rising timed sleep request latches
 * it; nonzero 0x740 powers the abstract analog domain down, and 4 or 0x20 at
 * 0x744 powers the abstract baseband down. Cancel or restoration after the
 * REAL RTC comparator restores both domains. Writes never produce a ready
 * state. Readback/zero cold state/digital-reset retention are model policies.
 * The output lines expose that abstract state for tests/future peripherals;
 * they do not stop the CPU, simulate RF/PLL settling or implement deep-sleep
 * reset. See docs/ESP8266_RTC_REGISTER_RESEARCH.md for evidence and limits.
 */
static void esp8266_rtc_power_update(Esp8266RtcState *s)
{
    bool asleep = s->power_approx && s->power_sleeping;

    qemu_set_irq(s->power_state[0], !asleep || !s->active_sleep_profile);
    qemu_set_irq(s->power_state[1], !asleep || !s->active_bb_profile);
    qemu_set_irq(s->power_state[2], asleep);
}

static void esp8266_rtc_power_request(Esp8266RtcState *s, bool request)
{
    if (s->power_approx && request && !s->power_sleeping) {
        s->active_sleep_profile = s->sleep_power_profile;
        s->active_bb_profile = s->bb_power_profile;
        /* Our two 12-bit wait counts use RTC ticks, not measured PLL time. */
        s->active_wait_ticks = s->power_control_profile ?
            extract32(s->clock_wait_profile, 0, 12) +
            extract32(s->clock_wait_profile, 12, 12) : 0;
        if (s->power_control_profile) {
            /* Our byte-count interpretation of the two analog profiles. */
            for (int word = 0; word < 2; word++) {
                for (int byte = 0; byte < 4; byte++) {
                    s->active_wait_ticks +=
                        extract32(s->analog_config[word], 8 * byte, 8);
                }
            }
        }
    }
    s->power_sleeping = s->power_approx && request;
    s->clock_phase = s->power_sleeping ? 1 : 0;
    esp8266_rtc_power_update(s);
}

/*
 * Further APPROXIMATION: the SDK selects 0x800000/50/70 or 0x19c06a at 0x700,
 * wait profiles 0xc8064/0x3203c/0x640c8 at 0x70c and power words at 0x710.
 * We retain only those power profiles, and infer two 12-bit wait counters.
 * A nonzero 0x700 profile enables our clock-restoration delay after the real
 * comparator. Zero selects no extra delay. Both counts use RTC ticks and are
 * sampled per request. These units/fields are OUR policy, not silicon facts.
 * 0x710 is retained profile/readback only: no claimed CPU/PLL frequency effect.
 * 0x7a8 admits the observed zero pad profile only; nonzero routing is absent.
 * No profile write, polling read or clock setup creates a ready interrupt.
 */
static MemTxResult esp8266_rtc_power_control_read(void *opaque, hwaddr addr,
                                                uint64_t *value, unsigned size,
                                                MemTxAttrs attrs)
{
    Esp8266RtcState *s = opaque;

    if (!s->power_approx) {
        return MEMTX_ERROR;
    }
    *value = s->power_control_profile;
    return MEMTX_OK;
}

static MemTxResult esp8266_rtc_power_control_write(void *opaque, hwaddr addr,
                                                 uint64_t value, unsigned size,
                                                 MemTxAttrs attrs)
{
    Esp8266RtcState *s = opaque;

    if (s->power_approx && (value == 0 || value == 0x800000 ||
        value == 0x800050 || value == 0x800070 || value == 0x19c06a)) {
        s->power_control_profile = value;
        return MEMTX_OK;
    }
    qemu_log_mask(LOG_UNIMP, "Invalid write at addr 0x60000700, "
                  "esp8266.rtc unsupported power control\n");
    return MEMTX_ERROR;
}

static MemTxResult esp8266_rtc_clock_read(void *opaque, hwaddr addr,
                                        uint64_t *value, unsigned size,
                                        MemTxAttrs attrs)
{
    Esp8266RtcState *s = opaque;

    if (!s->power_approx) {
        return MEMTX_ERROR;
    }
    *value = addr ? s->clock_power_profile : s->clock_wait_profile;
    return MEMTX_OK;
}

static MemTxResult esp8266_rtc_clock_write(void *opaque, hwaddr addr,
                                         uint64_t value, unsigned size,
                                         MemTxAttrs attrs)
{
    Esp8266RtcState *s = opaque;

    if (s->power_approx) {
        if (!addr && !(value & 0xff000000)) {
            s->clock_wait_profile = value;
            return MEMTX_OK;
        }
        if (addr == 4 && (value == 0 || value == 0xf0000000 ||
                         value == 0xd6000000 || value == 0x50000000 ||
                         value == 0xfe000000 ||
                         value == SDK_RF_INIT_CLOCK_PROFILE)) {
            /*
             * OUR APPROXIMATION: SDK RF-init's F2 and restart's FE words are
             * retained latches. Bit25's physical clock meaning is unknown;
             * no clock/radio readiness, timer, IRQ or CPU reset is generated.
             */
            s->clock_power_profile = value;
            return MEMTX_OK;
        }
    }
    qemu_log_mask(LOG_UNIMP, "Invalid write at addr 0x%08x, "
                  "esp8266.rtc unsupported clock profile\n",
                  ESP8266_RTC_CLOCK_CONFIG_BASE + (unsigned)addr);
    return MEMTX_ERROR;
}

static MemTxResult esp8266_rtc_wake_pad_read(void *opaque, hwaddr addr,
                                           uint64_t *value, unsigned size,
                                           MemTxAttrs attrs)
{
    if (!ESP8266_RTC(opaque)->power_approx) {
        return MEMTX_ERROR;
    }
    *value = 0;
    return MEMTX_OK;
}

static MemTxResult esp8266_rtc_wake_pad_write(void *opaque, hwaddr addr,
                                            uint64_t value, unsigned size,
                                            MemTxAttrs attrs)
{
    if (ESP8266_RTC(opaque)->power_approx && value == 0) {
        return MEMTX_OK;
    }
    qemu_log_mask(LOG_UNIMP, "Invalid write at addr 0x600007a8, "
                  "esp8266.rtc unsupported wake-pad profile\n");
    return MEMTX_ERROR;
}

static const MemoryRegionOps esp8266_rtc_power_control_ops = {
    .read_with_attrs = esp8266_rtc_power_control_read,
    .write_with_attrs = esp8266_rtc_power_control_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static const MemoryRegionOps esp8266_rtc_clock_ops = {
    .read_with_attrs = esp8266_rtc_clock_read,
    .write_with_attrs = esp8266_rtc_clock_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static const MemoryRegionOps esp8266_rtc_wake_pad_ops = {
    .read_with_attrs = esp8266_rtc_wake_pad_read,
    .write_with_attrs = esp8266_rtc_wake_pad_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

/*
 * Explicitly hypothetical analog/pad initialization profiles. These are OUR
 * interpretation of SDK reset writes, not known physical bit definitions.
 * 0x748/74c are modeled as additional byte-count restoration stages, sampled
 * per request. The other accepted words retain only the known zero/7 profile;
 * no RF, pad-routing or ready-status effect is claimed. Unknown holes and
 * other values still fail. All of this requires rtc-power-approx=on.
 */
static bool esp8266_rtc_analog_offset(hwaddr addr)
{
    return addr == 0 || addr == 4 ||
           (addr >= 0x10 && addr <= 0x1c);
}

static MemTxResult esp8266_rtc_analog_read(void *opaque, hwaddr addr,
                                         uint64_t *value, unsigned size,
                                         MemTxAttrs attrs)
{
    Esp8266RtcState *s = opaque;

    if (!s->power_approx || !esp8266_rtc_analog_offset(addr)) {
        return MEMTX_ERROR;
    }
    *value = s->analog_config[addr / 4];
    return MEMTX_OK;
}

static MemTxResult esp8266_rtc_analog_write(void *opaque, hwaddr addr,
                                          uint64_t value, unsigned size,
                                          MemTxAttrs attrs)
{
    Esp8266RtcState *s = opaque;
    uint32_t allowed = 0;

    switch (addr) {
    case 0:
        allowed = 0x20302020;
        break;
    case 4:
        allowed = 0x20500000;
        break;
    case 0x14:
    case 0x18:
        allowed = 7;
        break;
    }
    if (s->power_approx && esp8266_rtc_analog_offset(addr) &&
        (value == 0 || value == allowed)) {
        s->analog_config[addr / 4] = value;
        return MEMTX_OK;
    }
    qemu_log_mask(LOG_UNIMP, "Invalid write at addr 0x%08x, "
                  "esp8266.rtc unsupported analog profile\n",
                  ESP8266_RTC_ANALOG_CONFIG_BASE + (unsigned)addr);
    return MEMTX_ERROR;
}

static MemTxResult esp8266_rtc_pad_tail_read(void *opaque, hwaddr addr,
                                           uint64_t *value, unsigned size,
                                           MemTxAttrs attrs)
{
    if (!ESP8266_RTC(opaque)->power_approx) {
        return MEMTX_ERROR;
    }
    *value = 0;
    return MEMTX_OK;
}

static MemTxResult esp8266_rtc_pad_tail_write(void *opaque, hwaddr addr,
                                            uint64_t value, unsigned size,
                                            MemTxAttrs attrs)
{
    if (ESP8266_RTC(opaque)->power_approx && !value) {
        return MEMTX_OK;
    }
    qemu_log_mask(LOG_UNIMP, "Invalid write at addr 0x%08x, "
                  "esp8266.rtc unsupported pad-tail profile\n",
                  ESP8266_RTC_PAD_TAIL_BASE + (unsigned)addr);
    return MEMTX_ERROR;
}

static const MemoryRegionOps esp8266_rtc_analog_ops = {
    .read_with_attrs = esp8266_rtc_analog_read,
    .write_with_attrs = esp8266_rtc_analog_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static const MemoryRegionOps esp8266_rtc_pad_tail_ops = {
    .read_with_attrs = esp8266_rtc_pad_tail_read,
    .write_with_attrs = esp8266_rtc_pad_tail_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static MemTxResult esp8266_rtc_power_read(void *opaque, hwaddr address,
                                        uint64_t *value, unsigned size,
                                        MemTxAttrs attrs)
{
    Esp8266RtcState *s = opaque;

    if (!s->power_approx) {
        return MEMTX_ERROR;
    }
    *value = address ? s->bb_power_profile : s->sleep_power_profile;
    return MEMTX_OK;
}

static MemTxResult esp8266_rtc_power_write(void *opaque, hwaddr address,
                                         uint64_t value, unsigned size,
                                         MemTxAttrs attrs)
{
    Esp8266RtcState *s = opaque;

    if (s->power_approx) {
        if (!address && (value == 0 || value == 0xfff ||
                         value == UINT32_MAX)) {
            s->sleep_power_profile = value;
            return MEMTX_OK;
        }
        if (address == 4 && (value == 0 || value == 4 || value == 0x20)) {
            s->bb_power_profile = value;
            return MEMTX_OK;
        }
    }
    qemu_log_mask(LOG_UNIMP,
                  "esp8266.rtc: unsupported power profile +0x%02x\n",
                  (unsigned)address);
    return MEMTX_ERROR;
}

static const MemoryRegionOps esp8266_rtc_power_ops = {
    .read_with_attrs = esp8266_rtc_power_read,
    .write_with_attrs = esp8266_rtc_power_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

void esp8266_rtc_watchdog_reset(Esp8266RtcState *s)
{
    /* Official OWDT_RESET hardware cause; preserve other retained state. */
    s->reset_cause = WATCHDOG_RESET;
}

static void esp8266_rtc_gpio_update(Esp8266RtcState *s)
{
    bool level = s->gpio_out;
    bool enabled = (s->gpio_pad & GPIO_PAD_SELECT) && s->gpio_enable;
    bool old_level = s->gpio_output_level;
    bool old_enabled = s->gpio_output_enabled;

    /* Commit before feedback callbacks. No GPIO16 interrupt is supplied. */
    s->gpio_output_level = level;
    s->gpio_output_enabled = enabled;
    if (old_level != level) {
        qemu_set_irq(s->gpio16_drive[0], level);
    }
    if (old_enabled != enabled) {
        qemu_set_irq(s->gpio16_drive[1], enabled);
    }
}

static void esp8266_rtc_gpio_input(void *opaque, int n, int level)
{
    Esp8266RtcState *s = opaque;

    /* As on GPIO0..15, negative level releases a logical external driver. */
    s->gpio_external_driven = level >= 0;
    s->gpio_external_level = level > 0;
}

static MemTxResult esp8266_rtc_gpio_read(void *opaque, hwaddr address,
                                       uint64_t *value, unsigned size,
                                       MemTxAttrs attrs)
{
    Esp8266RtcState *s = opaque;

    switch (address) {
    case 0: /* RTC_GPIO_OUT */
        *value = s->gpio_out;
        return MEMTX_OK;
    case 0x0c: /* RTC_GPIO_ENABLE */
        *value = s->gpio_enable;
        return MEMTX_OK;
    case 0x24: /* RTC_GPIO_IN_DATA */
        if (!(s->gpio_pad & GPIO_PAD_SELECT)) {
            break; /* Input behavior in an alternate function is unqualified. */
        }
        if (s->gpio_output_enabled) {
            *value = s->gpio_out;
        } else {
            /* Released pads resolve low; no physical floating/strength. */
            *value = s->gpio_external_driven && s->gpio_external_level;
        }
        return MEMTX_OK;
    case 0x28: /* RTC_GPIO_CONF: SDK selects manual GPIO control with zero. */
        *value = 0;
        return MEMTX_OK;
    case 0x38: /* PAD_XPD_DCDC_CONF */
        *value = s->gpio_pad;
        return MEMTX_OK;
    case 0x18: /* Unknown 0x780/794/798/79c: approximate zero profile only. */
    case 0x2c:
    case 0x30:
    case 0x34:
        if (s->power_approx) {
            *value = 0;
            return MEMTX_OK;
        }
        break;
    }
    qemu_log_mask(LOG_UNIMP, "esp8266.rtc: unsupported GPIO read 0x%02x\n",
                  (unsigned)address);
    return MEMTX_ERROR;
}

static MemTxResult esp8266_rtc_gpio_write(void *opaque, hwaddr address,
                                        uint64_t value, unsigned size,
                                        MemTxAttrs attrs)
{
    Esp8266RtcState *s = opaque;

    switch (address) {
    case 0:
    case 0x0c:
        if (value & ~1U) {
            break;
        }
        if (!address) {
            s->gpio_out = value;
        } else {
            s->gpio_enable = value;
        }
        esp8266_rtc_gpio_update(s);
        return MEMTX_OK;
    case 0x28:
        if (value) {
            break; /* Automatic sleep/reset output routing is not modeled. */
        }
        return MEMTX_OK;
    case 0x38:
        /* SDK mux bits0/1/6 encode function1; pulldown is bit3. */
        if (value & ~(GPIO_PAD_SELECT | GPIO_PAD_PULLDOWN)) {
            break;
        }
        s->gpio_pad = value;
        esp8266_rtc_gpio_update(s);
        return MEMTX_OK;
    case 0x18:
    case 0x2c:
    case 0x30:
    case 0x34:
        /* Approximation only: no physical routing effect is inferred. */
        if (s->power_approx && !value) {
            return MEMTX_OK;
        }
        break;
    }
    qemu_log_mask(LOG_UNIMP, "esp8266.rtc: unsupported GPIO write 0x%02x\n",
                  (unsigned)address);
    return MEMTX_ERROR;
}

static const MemoryRegionOps esp8266_rtc_gpio_ops = {
    .read_with_attrs = esp8266_rtc_gpio_read,
    .write_with_attrs = esp8266_rtc_gpio_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static void esp8266_rtc_update_irq(Esp8266RtcState *s)
{
    qemu_set_irq(s->irq, !!(s->interrupt_pending & s->interrupt_enable));
}

static uint64_t esp8266_rtc_ticks(Esp8266RtcState *s)
{
    int64_t elapsed = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) -
                      s->counter_origin_ns;

    return clock_ns_to_ticks(s->rtc_clock, elapsed);
}

static void esp8266_rtc_maybe_gpio_wake(Esp8266RtcState *s);

static void esp8266_rtc_schedule_alarm(Esp8266RtcState *s)
{
    uint64_t ticks = esp8266_rtc_ticks(s);
    uint32_t delta = s->alarm - (uint32_t)ticks;
    bool requested = (s->control & SLEEP_REQUEST) &&
                     (s->wakeup_enable & TIMER_WAKE_ENABLE);
    bool preparing = s->power_approx && s->alarm_prepared &&
                     !s->prepared_alarm_elapsed;

    timer_del(s->alarm_timer);
    timer_del(s->clock_ready_timer);
    s->clock_phase = s->power_sleeping ? 1 : 0;
    if (requested && s->power_approx && s->prepared_alarm_elapsed) {
        /* Consume an earlier real comparator event on the next timer turn. */
        timer_mod(s->alarm_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    } else if (requested || preparing) {
        uint64_t elapsed = clock_ticks_to_ns(s->rtc_clock, ticks + delta);

        /* Equality comparator: a past value waits for the 32-bit wrap. */
        elapsed = MIN(elapsed, INT64_MAX - s->counter_origin_ns);
        timer_mod(s->alarm_timer, s->counter_origin_ns + elapsed);
    }
    esp8266_rtc_maybe_gpio_wake(s);
}

static void esp8266_rtc_wake_complete(void *opaque)
{
    Esp8266RtcState *s = opaque;

    if (s->power_approx && s->clock_phase == 2) {
        qemu_log_mask(LOG_UNIMP, "esp8266.rtc: approximate clock ready, "
                      "counter=%" PRIu64 "\n", esp8266_rtc_ticks(s));
    }
    s->control &= ~SLEEP_REQUEST;
    esp8266_rtc_power_request(s, false);
    s->wakeup_cause = s->wake_event_cause;
    s->interrupt_pending |= WAKE_INTERRUPT;
    esp8266_rtc_update_irq(s);
}

static void esp8266_rtc_begin_wake(Esp8266RtcState *s, uint32_t cause)
{
    if (!(s->control & SLEEP_REQUEST) ||
        (s->power_approx && s->clock_phase == 2)) {
        return;
    }
    /* First eligible source wins; held levels cannot restart recovery. */
    timer_del(s->alarm_timer);
    s->alarm_prepared = false;
    s->prepared_alarm_elapsed = 0;
    s->wake_event_cause = cause;

    if (s->power_approx && s->active_wait_ticks) {
        int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
        uint64_t delay = clock_ticks_to_ns(s->rtc_clock, s->active_wait_ticks);

        s->clock_phase = 2;
        if (cause == TIMER_WAKE_ENABLE) {
            qemu_log_mask(LOG_UNIMP, "esp8266.rtc: approximate comparator, "
                          "counter=%" PRIu64 ", restore-ticks=%u\n",
                          esp8266_rtc_ticks(s), s->active_wait_ticks);
        }
        timer_mod(s->clock_ready_timer, now + MIN(delay, INT64_MAX - now));
    } else {
        esp8266_rtc_wake_complete(s);
    }
}

static void esp8266_rtc_alarm_expire(void *opaque)
{
    Esp8266RtcState *s = opaque;

    /*
     * OUR APPROXIMATION: the always-on comparator can latch an equality
     * event during preparation, before SLEEP_REQUEST. SDK PLL preparation
     * programs counter+3 then performs eleven I2C transfers before arming.
     * Trace26 found target 3464 past at counter 19630 with the request set.
     * No IRQ or ready state is produced until a timer-enabled request; a
     * new alarm or explicit cancellation discards the event. An alarm first
     * programmed in the past still waits for wrap. This is not a verified
     * silicon latch, and strict mode retains request-only equality behavior.
     */
    if (s->power_approx) {
        s->prepared_alarm_elapsed = 1;
        if (!(s->control & SLEEP_REQUEST) ||
            !(s->wakeup_enable & TIMER_WAKE_ENABLE)) {
            qemu_log_mask(LOG_UNIMP,
                          "esp8266.rtc: approximate prepared comparator, "
                          "counter=%" PRIu64 "\n", esp8266_rtc_ticks(s));
            return;
        }
    }
    esp8266_rtc_begin_wake(s, TIMER_WAKE_ENABLE);
}

static void esp8266_rtc_maybe_gpio_wake(Esp8266RtcState *s)
{
    if (s->gpio_wake_level && (s->wakeup_enable & GPIO_WAKE_ENABLE)) {
        esp8266_rtc_begin_wake(s, GPIO_WAKE_ENABLE);
    }
}

static void esp8266_rtc_gpio_wakeup(void *opaque, int n, int level)
{
    Esp8266RtcState *s = opaque;

    s->gpio_wake_level = !!level;
    esp8266_rtc_maybe_gpio_wake(s);
}

static uint64_t esp8266_rtc_counter_read(void *opaque, hwaddr address,
                                       unsigned size)
{
    return (uint32_t)esp8266_rtc_ticks(opaque);
}

static MemTxResult esp8266_rtc_counter_write(void *opaque, hwaddr address,
                                            uint64_t value, unsigned size,
                                            MemTxAttrs attrs)
{
    qemu_log_mask(LOG_GUEST_ERROR, "esp8266.rtc: write to readonly counter\n");
    return MEMTX_ERROR;
}

static uint64_t esp8266_rtc_alarm_read(void *opaque, hwaddr address,
                                     unsigned size)
{
    Esp8266RtcState *s = opaque;

    return s->alarm;
}

static void esp8266_rtc_alarm_write(void *opaque, hwaddr address,
                                  uint64_t value, unsigned size)
{
    Esp8266RtcState *s = opaque;

    s->alarm = value;
    s->alarm_prepared = s->power_approx;
    s->prepared_alarm_elapsed = 0;
    esp8266_rtc_schedule_alarm(s);
}

static void esp8266_rtc_event(void *opaque, int n, int level)
{
    Esp8266RtcState *s = opaque;
    uint32_t bit = BIT(n);

    /* Event inputs are pulses; acknowledgement does not create a new event. */
    if (level && !(s->event_levels & bit)) {
        s->interrupt_pending |= bit;
    }
    s->event_levels = deposit32(s->event_levels, n, 1, !!level);
    esp8266_rtc_update_irq(s);
}

static uint64_t esp8266_rtc_interrupt_read(void *opaque, hwaddr address,
                                         unsigned size)
{
    Esp8266RtcState *s = opaque;

    switch (ESP8266_RTC_INT_ENABLE + address) {
    case ESP8266_RTC_INT_ENABLE:
        return s->interrupt_enable;
    case ESP8266_RTC_INT_CLEAR:
        return 0;
    case ESP8266_RTC_INT_STATUS:
        /* Pending causes remain observable while their CPU output is masked. */
        return s->interrupt_pending;
    default:
        g_assert_not_reached();
    }
}

static MemTxResult esp8266_rtc_interrupt_write(void *opaque, hwaddr address,
                                             uint64_t value, unsigned size,
                                             MemTxAttrs attrs)
{
    Esp8266RtcState *s = opaque;

    switch (ESP8266_RTC_INT_ENABLE + address) {
    case ESP8266_RTC_INT_ENABLE:
        if (value & ~ESP8266_RTC_INT_MASK) {
            qemu_log_mask(LOG_UNIMP, "esp8266.rtc: unsupported IRQ enables\n");
            return MEMTX_ERROR;
        }
        s->interrupt_enable = value;
        break;
    case ESP8266_RTC_INT_CLEAR:
        /* The stock SDK clears all causes with 0xffffffff here. */
        s->interrupt_pending &= ~value;
        break;
    case ESP8266_RTC_INT_STATUS:
        qemu_log_mask(LOG_GUEST_ERROR, "esp8266.rtc: write to IRQ status\n");
        return MEMTX_ERROR;
    default:
        g_assert_not_reached();
    }
    esp8266_rtc_update_irq(s);
    return MEMTX_OK;
}

static uint64_t esp8266_rtc_control_read(void *opaque, hwaddr address,
                                       unsigned size)
{
    Esp8266RtcState *s = opaque;

    return s->control;
}

static MemTxResult esp8266_rtc_control_write(void *opaque, hwaddr address,
                                           uint64_t value, unsigned size,
                                           MemTxAttrs attrs)
{
    Esp8266RtcState *s = opaque;

    if ((value & ~(ROM_CONTROL_FIELD | SLEEP_REQUEST)) ||
        ((value & SLEEP_REQUEST) &&
         !(s->wakeup_enable & WAKE_ENABLE_MASK))) {
        qemu_log_mask(LOG_UNIMP, "esp8266.rtc: unsupported control write\n");
        return MEMTX_ERROR;
    }
    if ((s->control & SLEEP_REQUEST) && !(value & SLEEP_REQUEST)) {
        s->alarm_prepared = false;
        s->prepared_alarm_elapsed = 0;
    }
    s->control = value;
    esp8266_rtc_power_request(s, value & SLEEP_REQUEST);
    esp8266_rtc_schedule_alarm(s);
    return MEMTX_OK;
}

static uint64_t esp8266_rtc_state_read(void *opaque, hwaddr address,
                                     unsigned size)
{
    Esp8266RtcState *s = opaque;

    return address == 0 ? s->reset_cause :
           (s->wakeup_cause << 8) | s->wakeup_enable;
}

static MemTxResult esp8266_rtc_state_write(void *opaque, hwaddr address,
                                          uint64_t value, unsigned size,
                                          MemTxAttrs attrs)
{
    Esp8266RtcState *s = opaque;

    if (!address || (value & ~(WAKE_CAUSE_MASK | WAKE_ENABLE_MASK))) {
        qemu_log_mask(LOG_UNIMP, "Invalid write at addr 0x%08x, "
                      "esp8266.rtc unsupported wakeup fields\n",
                      ESP8266_RTC_STATE_BASE + (unsigned)address);
        return MEMTX_ERROR;
    }
    /* Status bits are readonly; the SDK preserves them in a masked update. */
    s->wakeup_enable = value & WAKE_ENABLE_MASK;
    esp8266_rtc_schedule_alarm(s);
    return MEMTX_OK;
}

static uint64_t esp8266_rtc_store_read(void *opaque, hwaddr address,
                                     unsigned size)
{
    Esp8266RtcState *s = opaque;

    return s->store[address / 4];
}

static void esp8266_rtc_store_write(void *opaque, hwaddr address,
                                  uint64_t value, unsigned size)
{
    Esp8266RtcState *s = opaque;

    s->store[address / 4] = value;
}

static uint64_t esp8266_rtc_ram_read(void *opaque, hwaddr address,
                                   unsigned size)
{
    Esp8266RtcState *s = opaque;

    return s->ram[address / 4];
}

static void esp8266_rtc_ram_write(void *opaque, hwaddr address,
                                uint64_t value, unsigned size)
{
    Esp8266RtcState *s = opaque;

    s->ram[address / 4] = value;
}

static const MemoryRegionOps esp8266_rtc_ram_ops = {
    .read = esp8266_rtc_ram_read,
    .write = esp8266_rtc_ram_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    /* Aligned word access, as used by the SDK RTC storage interfaces. */
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static const MemoryRegionOps esp8266_rtc_interrupt_ops = {
    .read = esp8266_rtc_interrupt_read,
    .write_with_attrs = esp8266_rtc_interrupt_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static const MemoryRegionOps esp8266_rtc_state_ops = {
    .read = esp8266_rtc_state_read,
    .write_with_attrs = esp8266_rtc_state_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static const MemoryRegionOps esp8266_rtc_counter_ops = {
    .read = esp8266_rtc_counter_read,
    .write_with_attrs = esp8266_rtc_counter_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static const MemoryRegionOps esp8266_rtc_alarm_ops = {
    .read = esp8266_rtc_alarm_read,
    .write = esp8266_rtc_alarm_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static const MemoryRegionOps esp8266_rtc_control_ops = {
    .read = esp8266_rtc_control_read,
    .write_with_attrs = esp8266_rtc_control_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static const MemoryRegionOps esp8266_rtc_store_ops = {
    .read = esp8266_rtc_store_read,
    .write = esp8266_rtc_store_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static void esp8266_rtc_init(Object *obj)
{
    Esp8266RtcState *s = ESP8266_RTC(obj);

    /* Deterministic reference oscillator, not a silicon frequency guarantee. */
    s->rtc_clock = qdev_init_clock_out(DEVICE(obj), "rtc-clock");
    clock_set_ns(s->rtc_clock, 5750);
    s->counter_origin_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    s->alarm_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL,
                                   esp8266_rtc_alarm_expire, s);
    s->clock_ready_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL,
                                         esp8266_rtc_wake_complete, s);
    /* Power-on starts this domain. Digital resets do not restart it. */
    s->reset_cause = POWER_ON_RESET;
    memory_region_init_io(&s->state_mmio, obj, &esp8266_rtc_state_ops, s,
                          "esp8266.rtc.status", 8);
    memory_region_init_io(&s->store_mmio, obj, &esp8266_rtc_store_ops, s,
                          "esp8266.rtc.store", sizeof(s->store));
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->state_mmio);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->store_mmio);
    /* Retained request latch; timer-only wake uses the real RTC comparator. */
    memory_region_init_io(&s->control_mmio, obj, &esp8266_rtc_control_ops, s,
                          "esp8266.rtc.control-subset", 4);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->control_mmio);
    /* Zero cold policy; the always-on RAM is not cleared on digital reset. */
    memory_region_init_io(&s->ram_mmio, obj, &esp8266_rtc_ram_ops, s,
                          "esp8266.rtc.ram", sizeof(s->ram));
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->ram_mmio);
    /* Three cause bits used by the ROM, without an invented analog producer. */
    memory_region_init_io(&s->interrupt_mmio, obj, &esp8266_rtc_interrupt_ops,
                          s, "esp8266.rtc.interrupts", 12);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->interrupt_mmio);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &s->irq);
    qdev_init_gpio_in_named(DEVICE(obj), esp8266_rtc_event, "event", 3);
    qdev_init_gpio_in_named(DEVICE(obj), esp8266_rtc_gpio_wakeup,
                            "gpio-wakeup", 1);
    memory_region_init_io(&s->alarm_mmio, obj, &esp8266_rtc_alarm_ops, s,
                          "esp8266.rtc.alarm", 4);
    memory_region_init_io(&s->counter_mmio, obj, &esp8266_rtc_counter_ops, s,
                          "esp8266.rtc.counter", 4);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->alarm_mmio);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->counter_mmio);
    memory_region_init_io(&s->gpio_mmio, obj, &esp8266_rtc_gpio_ops, s,
                          "esp8266.rtc.gpio16", 0x3c);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->gpio_mmio);
    qdev_init_gpio_in_named(DEVICE(obj), esp8266_rtc_gpio_input,
                            "gpio16-input", 1);
    qdev_init_gpio_out_named(DEVICE(obj), s->gpio16_drive, "gpio16-drive", 2);
    memory_region_init_io(&s->power_profile_mmio, obj, &esp8266_rtc_power_ops,
                          s, "esp8266.rtc.power-profile-approx", 8);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->power_profile_mmio);
    qdev_init_gpio_out_named(DEVICE(obj), s->power_state, "power-state", 3);
    object_property_add_uint32_ptr(obj, "sleep-power-profile",
                                   &s->sleep_power_profile, OBJ_PROP_FLAG_READ);
    object_property_add_uint32_ptr(obj, "baseband-power-profile",
                                   &s->bb_power_profile, OBJ_PROP_FLAG_READ);
    memory_region_init_io(&s->power_control_mmio, obj,
                          &esp8266_rtc_power_control_ops, s,
                          "esp8266.rtc.power-control-approx", 4);
    memory_region_init_io(&s->clock_config_mmio, obj, &esp8266_rtc_clock_ops, s,
                          "esp8266.rtc.clock-config-approx", 8);
    memory_region_init_io(&s->wake_pad_mmio, obj, &esp8266_rtc_wake_pad_ops, s,
                          "esp8266.rtc.wake-pad-approx", 4);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->power_control_mmio);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->clock_config_mmio);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->wake_pad_mmio);
    memory_region_init_io(&s->analog_config_mmio, obj, &esp8266_rtc_analog_ops,
                          s, "esp8266.rtc.analog-profile-approx", 0x20);
    memory_region_init_io(&s->pad_tail_mmio, obj, &esp8266_rtc_pad_tail_ops,
                          s, "esp8266.rtc.pad-tail-approx", 12);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->analog_config_mmio);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->pad_tail_mmio);
    object_property_add_uint32_ptr(obj, "power-control-profile",
                                   &s->power_control_profile,
                                   OBJ_PROP_FLAG_READ);
    object_property_add_uint32_ptr(obj, "clock-wait-profile",
                                   &s->clock_wait_profile, OBJ_PROP_FLAG_READ);
    object_property_add_uint32_ptr(obj, "clock-power-profile",
                                   &s->clock_power_profile, OBJ_PROP_FLAG_READ);
    object_property_add_uint32_ptr(obj, "clock-restore-phase",
                                   &s->clock_phase, OBJ_PROP_FLAG_READ);
    object_property_add_uint32_ptr(obj, "prepared-alarm-elapsed",
                                   &s->prepared_alarm_elapsed,
                                   OBJ_PROP_FLAG_READ);
}

static void esp8266_rtc_finalize(Object *obj)
{
    timer_free(ESP8266_RTC(obj)->alarm_timer);
    timer_free(ESP8266_RTC(obj)->clock_ready_timer);
}

static void esp8266_rtc_reset(DeviceState *dev)
{
    Esp8266RtcState *s = ESP8266_RTC(dev);

    /* Retain the always-on domain, but restore its output after CPU reset. */
    esp8266_rtc_update_irq(s);
    esp8266_rtc_gpio_update(s);
    esp8266_rtc_power_update(s);
}

static const Property esp8266_rtc_properties[] = {
    DEFINE_PROP_BOOL("power-approx", Esp8266RtcState, power_approx, false),
    DEFINE_PROP_END_OF_LIST(),
};

static const VMStateDescription esp8266_rtc_vmstate = {
    .name = TYPE_ESP8266_RTC,
    .unmigratable = true,
};

static void esp8266_rtc_class_init(ObjectClass *klass, void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_legacy_reset(dc, esp8266_rtc_reset);
    device_class_set_props(dc, esp8266_rtc_properties);
    dc->vmsd = &esp8266_rtc_vmstate;
    dc->user_creatable = false;
}

static const TypeInfo esp8266_rtc_type = {
    .name = TYPE_ESP8266_RTC,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(Esp8266RtcState),
    .instance_init = esp8266_rtc_init,
    .instance_finalize = esp8266_rtc_finalize,
    .class_init = esp8266_rtc_class_init,
};

static void esp8266_rtc_register_types(void)
{
    type_register_static(&esp8266_rtc_type);
}

type_init(esp8266_rtc_register_types)

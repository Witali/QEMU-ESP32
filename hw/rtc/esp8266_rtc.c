/*
 * ESP8266 always-on reset status, interrupts and retained RTC storage.
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Register addresses/fields follow official RTOS SDK rtc_register.h,
 * eagle_soc.h and reset_reason.c. Interrupt bindings follow the retained
 * ROM; see the correction note in esp8266_rtc.h. The RTC timer request is
 * timed on QEMU_CLOCK_VIRTUAL. Analog/power domains remain unimplemented.
 */

#include "qemu/osdep.h"
#include "hw/rtc/esp8266_rtc.h"
#include "hw/irq.h"
#include "hw/qdev-clock.h"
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
#define TIMER_WAKE_INTERRUPT BIT(0)
#define WAKE_CAUSE_MASK (0x3f << 8)
#define GPIO_PAD_SELECT BIT(0)
#define GPIO_PAD_PULLDOWN BIT(3)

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

static void esp8266_rtc_schedule_alarm(Esp8266RtcState *s)
{
    uint64_t ticks = esp8266_rtc_ticks(s);
    uint32_t delta = s->alarm - (uint32_t)ticks;

    timer_del(s->alarm_timer);
    if ((s->control & SLEEP_REQUEST) &&
        (s->wakeup_enable & TIMER_WAKE_ENABLE)) {
        uint64_t elapsed = clock_ticks_to_ns(s->rtc_clock, ticks + delta);

        /* Equality comparator: a past value waits for the 32-bit wrap. */
        elapsed = MIN(elapsed, INT64_MAX - s->counter_origin_ns);
        timer_mod(s->alarm_timer, s->counter_origin_ns + elapsed);
    }
}

static void esp8266_rtc_alarm_expire(void *opaque)
{
    Esp8266RtcState *s = opaque;

    s->control &= ~SLEEP_REQUEST;
    s->wakeup_cause = TIMER_WAKE_ENABLE;
    s->interrupt_pending |= TIMER_WAKE_INTERRUPT;
    esp8266_rtc_update_irq(s);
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
         !(s->wakeup_enable & TIMER_WAKE_ENABLE))) {
        qemu_log_mask(LOG_UNIMP, "esp8266.rtc: unsupported control write\n");
        return MEMTX_ERROR;
    }
    s->control = value;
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

    if (!address || (value & ~(WAKE_CAUSE_MASK | TIMER_WAKE_ENABLE))) {
        qemu_log_mask(LOG_UNIMP, "esp8266.rtc: unsupported wakeup fields\n");
        return MEMTX_ERROR;
    }
    /* Status bits are readonly; the SDK preserves them in a masked update. */
    s->wakeup_enable = value & TIMER_WAKE_ENABLE;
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
    /* Power-on starts this domain. Digital resets do not restart it. */
    s->reset_cause = POWER_ON_RESET;
    memory_region_init_io(&s->state_mmio, obj, &esp8266_rtc_state_ops, s,
                          "esp8266.rtc.status", 8);
    memory_region_init_io(&s->store_mmio, obj, &esp8266_rtc_store_ops, s,
                          "esp8266.rtc.store", sizeof(s->store));
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->state_mmio);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->store_mmio);
    /* Inferred one-bit latch, zero cold policy; no sleep-event producer. */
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
}

static void esp8266_rtc_finalize(Object *obj)
{
    timer_free(ESP8266_RTC(obj)->alarm_timer);
}

static void esp8266_rtc_reset(DeviceState *dev)
{
    Esp8266RtcState *s = ESP8266_RTC(dev);

    /* Retain the always-on domain, but restore its output after CPU reset. */
    esp8266_rtc_update_irq(s);
    esp8266_rtc_gpio_update(s);
}

static const VMStateDescription esp8266_rtc_vmstate = {
    .name = TYPE_ESP8266_RTC,
    .unmigratable = true,
};

static void esp8266_rtc_class_init(ObjectClass *klass, void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_legacy_reset(dc, esp8266_rtc_reset);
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

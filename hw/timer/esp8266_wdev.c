/*
 * ESP8266 WDEV TSF0 timer subset, not a Wi-Fi controller or radio model.
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * RTOS SDK eagle_soc.h defines TSF0 addresses, control bit31 and event bit27.
 * task_wdt.c and pwm.c program intervals in microseconds. The exact linked
 * SDK wDev_ProcessFiq reads pending at 0x3ff20c20 and acknowledges bit27 at
 * 0x3ff20c24. The existing ESP8266 DPORT separately owns the interrupt mask.
 *
 * MODEL POLICIES, not verified silicon behavior: zero digital-reset state;
 * software half-writes immediately commit the composed 64-bit timestamp;
 * counter rebasing drops sub-microsecond fractions; target writes rearm the
 * one-shot comparator, and disable does not acknowledge a pending event.
 * Only the source-reviewed timer path is implemented. No TX/RX engine, RF,
 * sleep clock coupling or vendor Wi-Fi compatibility is claimed.
 */

#include "qemu/osdep.h"
#include "hw/timer/esp8266_wdev.h"
#include "hw/irq.h"
#include "migration/vmstate.h"
#include "qemu/bitops.h"
#include "qemu/module.h"

#define TSF_RUN BIT(31)
#define TIMER_ENABLE BIT(31)
#define TIMER_EVENT BIT(27)
#define NS_PER_TICK 1000ULL

enum {
    TSF_LOW = 0x04,
    TSF_HIGH = 0x08,
    TSF_CONFIGURATION = 0x14,
    TSF_SOFTWARE_LOW = 0x18,
    TSF_SOFTWARE_HIGH = 0x1c,
    TSF_TIMER_ENABLE = 0x98,
    TSF_TARGET_LOW = 0x9c,
    TSF_TARGET_HIGH = 0xa0,
};

static uint64_t esp8266_wdev_time(Esp8266WdevTimerState *s)
{
    uint64_t value = s->tsf_base;

    if (s->configuration & TSF_RUN) {
        value += (qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) - s->tsf_origin_ns) /
                 NS_PER_TICK;
    }
    return value;
}

static void esp8266_wdev_update_irq(Esp8266WdevTimerState *s)
{
    bool level = !!s->pending;

    /* Match DPORT's transition-only event contract; no redundant NMI edges. */
    if (s->output_level != level) {
        s->output_level = level;
        qemu_set_irq(s->irq, level);
    }
}

static void esp8266_wdev_schedule(Esp8266WdevTimerState *s)
{
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    uint64_t delta = s->target - esp8266_wdev_time(s);

    timer_del(s->timer);
    if (!(s->configuration & TSF_RUN) ||
        !(s->timer_enable & TIMER_ENABLE) || s->fired) {
        return;
    }
    /* Past targets wait for 64-bit wrap; do not overflow the host deadline. */
    if (delta <= (INT64_MAX - now) / NS_PER_TICK) {
        uint64_t fraction = (now - s->tsf_origin_ns) % NS_PER_TICK;
        uint64_t delay = delta * NS_PER_TICK;

        /* Equality in the current tick is dispatched on the next timer turn. */
        timer_mod(s->timer, now + (delta ? delay - fraction : 0));
    }
}

static void esp8266_wdev_expire(void *opaque)
{
    Esp8266WdevTimerState *s = opaque;

    s->fired = true;
    s->pending |= TIMER_EVENT;
    esp8266_wdev_update_irq(s);
}

static MemTxResult esp8266_wdev_tsf_read(void *opaque, hwaddr address,
                                       uint64_t *value, unsigned size,
                                       MemTxAttrs attrs)
{
    Esp8266WdevTimerState *s = opaque;

    switch (address) {
    case TSF_LOW:
        *value = (uint32_t)esp8266_wdev_time(s);
        break;
    case TSF_HIGH:
        *value = esp8266_wdev_time(s) >> 32;
        break;
    case TSF_CONFIGURATION:
        *value = s->configuration;
        break;
    case TSF_SOFTWARE_LOW:
        *value = (uint32_t)s->software_time;
        break;
    case TSF_SOFTWARE_HIGH:
        *value = s->software_time >> 32;
        break;
    case TSF_TIMER_ENABLE:
        *value = s->timer_enable;
        break;
    case TSF_TARGET_LOW:
        *value = (uint32_t)s->target;
        break;
    case TSF_TARGET_HIGH:
        *value = s->target >> 32;
        break;
    default:
        *value = 0;
        return MEMTX_ERROR;
    }
    return MEMTX_OK;
}

static MemTxResult esp8266_wdev_tsf_write(void *opaque, hwaddr address,
                                        uint64_t value, unsigned size,
                                        MemTxAttrs attrs)
{
    Esp8266WdevTimerState *s = opaque;
    unsigned shift;

    switch (address) {
    case TSF_CONFIGURATION:
        if (value & ~TSF_RUN) {
            return MEMTX_ERROR;
        }
        if (s->configuration != value) {
            s->tsf_base = esp8266_wdev_time(s);
            s->tsf_origin_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
        }
        s->configuration = value;
        break;
    case TSF_SOFTWARE_LOW:
    case TSF_SOFTWARE_HIGH:
        shift = address == TSF_SOFTWARE_LOW ? 0 : 32;
        s->software_time = deposit64(s->software_time, shift, 32, value);
        s->tsf_base = s->software_time;
        s->tsf_origin_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
        break;
    case TSF_TIMER_ENABLE:
        if (value & ~TIMER_ENABLE) {
            return MEMTX_ERROR;
        }
        if (!(value & TIMER_ENABLE) || !s->timer_enable) {
            s->fired = false;
        }
        s->timer_enable = value;
        break;
    case TSF_TARGET_LOW:
    case TSF_TARGET_HIGH:
        shift = address == TSF_TARGET_LOW ? 0 : 32;
        s->target = deposit64(s->target, shift, 32, value);
        s->fired = false;
        break;
    default:
        return MEMTX_ERROR;
    }
    esp8266_wdev_schedule(s);
    return MEMTX_OK;
}

static uint64_t esp8266_wdev_count_read(void *opaque, hwaddr address,
                                      unsigned size)
{
    Esp8266WdevTimerState *s = opaque;

    return (uint32_t)((qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) -
                       s->count_origin_ns) / NS_PER_TICK);
}

static uint64_t esp8266_wdev_event_read(void *opaque, hwaddr address,
                                      unsigned size)
{
    Esp8266WdevTimerState *s = opaque;

    return address ? 0 : s->pending;
}

static MemTxResult esp8266_wdev_event_write(void *opaque, hwaddr address,
                                          uint64_t value, unsigned size,
                                          MemTxAttrs attrs)
{
    Esp8266WdevTimerState *s = opaque;

    if (!address) {
        return MEMTX_ERROR;
    }
    s->pending &= ~value;
    esp8266_wdev_update_irq(s);
    return MEMTX_OK;
}

static uint64_t esp8266_wdev_tx_status_read(void *opaque, hwaddr address,
                                          unsigned size)
{
    /* FIQ reads this unconditionally; no TX engine can produce status here. */
    return 0;
}

static MemTxResult esp8266_wdev_readonly_write(void *opaque, hwaddr address,
                                             uint64_t value, unsigned size,
                                             MemTxAttrs attrs)
{
    return MEMTX_ERROR;
}

#define WDEV_OPS(read_cb, write_cb) \
    .read = read_cb, \
    .write_with_attrs = write_cb, \
    .endianness = DEVICE_LITTLE_ENDIAN, \
    .valid = { .min_access_size = 4, .max_access_size = 4 }, \
    .impl = { .min_access_size = 4, .max_access_size = 4 }

static const MemoryRegionOps esp8266_wdev_count_ops = {
    WDEV_OPS(esp8266_wdev_count_read, esp8266_wdev_readonly_write),
};

static const MemoryRegionOps esp8266_wdev_event_ops = {
    WDEV_OPS(esp8266_wdev_event_read, esp8266_wdev_event_write),
};

static const MemoryRegionOps esp8266_wdev_tx_status_ops = {
    WDEV_OPS(esp8266_wdev_tx_status_read, esp8266_wdev_readonly_write),
};

static const MemoryRegionOps esp8266_wdev_tsf_ops = {
    .read_with_attrs = esp8266_wdev_tsf_read,
    .write_with_attrs = esp8266_wdev_tsf_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static void esp8266_wdev_reset(DeviceState *dev)
{
    Esp8266WdevTimerState *s = ESP8266_WDEV_TIMER(dev);

    timer_del(s->timer);
    s->count_origin_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    s->tsf_origin_ns = s->count_origin_ns;
    s->tsf_base = 0;
    s->software_time = 0;
    s->target = 0;
    s->configuration = 0;
    s->timer_enable = 0;
    s->pending = 0;
    s->fired = false;
    esp8266_wdev_update_irq(s);
}

static void esp8266_wdev_init(Object *obj)
{
    Esp8266WdevTimerState *s = ESP8266_WDEV_TIMER(obj);
    SysBusDevice *dev = SYS_BUS_DEVICE(obj);

    s->timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, esp8266_wdev_expire, s);
    memory_region_init_io(&s->count_mmio, obj, &esp8266_wdev_count_ops, s,
                          "esp8266.wdev-count", 4);
    memory_region_init_io(&s->event_mmio, obj, &esp8266_wdev_event_ops, s,
                          "esp8266.wdev-events", 8);
    memory_region_init_io(&s->tx_status_mmio, obj,
                          &esp8266_wdev_tx_status_ops, s,
                          "esp8266.wdev-empty-tx-status", 4);
    memory_region_init_io(&s->tsf_mmio, obj, &esp8266_wdev_tsf_ops, s,
                          "esp8266.wdev-tsf0", 0xa4);
    sysbus_init_mmio(dev, &s->count_mmio);
    sysbus_init_mmio(dev, &s->event_mmio);
    sysbus_init_mmio(dev, &s->tx_status_mmio);
    sysbus_init_mmio(dev, &s->tsf_mmio);
    sysbus_init_irq(dev, &s->irq);
}

static void esp8266_wdev_finalize(Object *obj)
{
    timer_free(ESP8266_WDEV_TIMER(obj)->timer);
}

static const VMStateDescription esp8266_wdev_vmstate = {
    .name = TYPE_ESP8266_WDEV_TIMER,
    .unmigratable = true,
};

static void esp8266_wdev_class_init(ObjectClass *klass, void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_legacy_reset(dc, esp8266_wdev_reset);
    dc->vmsd = &esp8266_wdev_vmstate;
    dc->user_creatable = false;
}

static const TypeInfo esp8266_wdev_type = {
    .name = TYPE_ESP8266_WDEV_TIMER,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(Esp8266WdevTimerState),
    .instance_init = esp8266_wdev_init,
    .instance_finalize = esp8266_wdev_finalize,
    .class_init = esp8266_wdev_class_init,
};

static void esp8266_wdev_register_types(void)
{
    type_register_static(&esp8266_wdev_type);
}

type_init(esp8266_wdev_register_types)

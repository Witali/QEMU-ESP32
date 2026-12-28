/*
 * ESP8266 always-on reset status, interrupts and retained RTC storage.
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Register addresses/fields follow official RTOS SDK rtc_register.h,
 * eagle_soc.h and reset_reason.c. Interrupt bindings follow the retained
 * ROM; see the correction note in esp8266_rtc.h. Sleep/analog registers
 * remain unmapped; no sleep or radio-ready events are synthesized.
 */

#include "qemu/osdep.h"
#include "hw/rtc/esp8266_rtc.h"
#include "hw/irq.h"
#include "migration/vmstate.h"
#include "qemu/bitops.h"
#include "qemu/log.h"
#include "qemu/module.h"

#define POWER_ON_RESET 1
/* The retained ROM reset-reason helper reads/modifies/clears this bit. */
#define ROM_CONTROL_FIELD BIT(21)

static void esp8266_rtc_update_irq(Esp8266RtcState *s)
{
    qemu_set_irq(s->irq, !!(s->interrupt_pending & s->interrupt_enable));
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

    /* Reject sleep/unknown requests rather than acknowledging their effects. */
    if (value & ~ROM_CONTROL_FIELD) {
        qemu_log_mask(LOG_UNIMP, "esp8266.rtc: unsupported control write\n");
        return MEMTX_ERROR;
    }
    s->control = value;
    return MEMTX_OK;
}

static uint64_t esp8266_rtc_state_read(void *opaque, hwaddr address,
                                     unsigned size)
{
    Esp8266RtcState *s = opaque;

    return address == 0 ? s->reset_cause : s->wakeup_cause << 8;
}

static void esp8266_rtc_state_write(void *opaque, hwaddr address,
                                  uint64_t value, unsigned size)
{
    qemu_log_mask(LOG_GUEST_ERROR,
                  "esp8266.rtc: write to reset/wakeup status\n");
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
    .write = esp8266_rtc_state_write,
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
}

static void esp8266_rtc_reset(DeviceState *dev)
{
    /* Retain the always-on domain, but restore its output after CPU reset. */
    esp8266_rtc_update_irq(ESP8266_RTC(dev));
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
    .class_init = esp8266_rtc_class_init,
};

static void esp8266_rtc_register_types(void)
{
    type_register_static(&esp8266_rtc_type);
}

type_init(esp8266_rtc_register_types)

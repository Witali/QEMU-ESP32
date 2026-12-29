/*
 * ESP8266 legacy interrupt-then-reset watchdog used by the RTOS SDK.
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Official SDK eagle_soc.h/task_wdt.c define the registers, feed value,
 * response mode zero and nominal 2^n * 0.8 ms periods. This is a virtual-time
 * functional model, not oscillator tolerance or a physical reset waveform.
 * Other response modes, live period reprogramming and the counter register
 * lack a reviewed contract and are rejected. Cold state is a disabled model
 * bootstrap policy, not a claim about a powered chip's hardware default.
 */

#include "qemu/osdep.h"
#include "hw/watchdog/esp8266_wdt.h"
#include "hw/irq.h"
#include "migration/vmstate.h"
#include "qemu/bitops.h"
#include "qemu/log.h"
#include "qemu/module.h"

#define WDT_ENABLE BIT(0)
#define WDT_RESPONSE (3U << 1)
#define WDT_CONTROL_MASK 0x3f
#define WDT_FEED 0x73
#define WDT_TICK_NS 800000LL

static void esp8266_wdt_arm(Esp8266WdtState *s)
{
    int64_t delay = WDT_TICK_NS << s->period[s->stage];

    s->remaining_ns = delay;
    if (!s->clock_gated) {
        timer_mod(s->timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + delay);
    }
}

/*
 * DPORT bit3 gates the WDT independently of its enable/IRQ controls.
 * OUR APPROXIMATION: retain the remaining stage duration and pending IRQ,
 * then resume at that duration. The physical counter phase/fraction and
 * feed-during-gate behavior have not been measured. Do not reload merely
 * because the same gate level is written again.
 */
static void esp8266_wdt_clock_gate(void *opaque, int n, int level)
{
    Esp8266WdtState *s = opaque;
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    if (s->clock_gated == !!level) {
        return;
    }
    if (level && timer_pending(s->timer)) {
        s->remaining_ns = MAX((int64_t)timer_expire_time_ns(s->timer) - now, 0);
        timer_del(s->timer);
    }
    s->clock_gated = !!level;
    if (!level && (s->control & WDT_ENABLE) && s->stage < 2) {
        timer_mod(s->timer, now + s->remaining_ns);
    }
}

static void esp8266_wdt_reload(Esp8266WdtState *s)
{
    timer_del(s->timer);
    s->stage = 0;
    s->remaining_ns = 0;
    qemu_set_irq(s->irq, 0);
    if (s->control & WDT_ENABLE) {
        esp8266_wdt_arm(s);
    }
}

static void esp8266_wdt_expire(void *opaque)
{
    Esp8266WdtState *s = opaque;

    if (!s->stage) {
        s->stage = 1;
        qemu_set_irq(s->irq, 1);
        esp8266_wdt_arm(s);
    } else {
        /* The board supplies the reset domain and standard watchdog policy. */
        s->stage = 2;
        qemu_irq_pulse(s->reset_request);
    }
}

static MemTxResult esp8266_wdt_read(void *opaque, hwaddr address,
                                  uint64_t *value, unsigned size,
                                  MemTxAttrs attrs)
{
    Esp8266WdtState *s = opaque;

    switch (address) {
    case 0:
        *value = s->control;
        return MEMTX_OK;
    case 4:
    case 8:
        *value = s->period[address / 4 - 1];
        return MEMTX_OK;
    default:
        qemu_log_mask(LOG_UNIMP, "esp8266.wdt: unsupported read at 0x%02x\n",
                      (unsigned)address);
        return MEMTX_ERROR;
    }
}

static MemTxResult esp8266_wdt_write(void *opaque, hwaddr address,
                                   uint64_t value, unsigned size,
                                   MemTxAttrs attrs)
{
    Esp8266WdtState *s = opaque;

    switch (address) {
    case 0:
        if ((value & ~WDT_CONTROL_MASK) || (value & WDT_RESPONSE)) {
            break;
        }
        if ((s->control ^ value) & WDT_ENABLE) {
            s->control = value;
            esp8266_wdt_reload(s);
        } else {
            /* Updating reset length or writing EN again is not a feed. */
            s->control = value;
        }
        return MEMTX_OK;
    case 4:
    case 8:
        if ((value & ~15U) || (s->control & WDT_ENABLE)) {
            break;
        }
        s->period[address / 4 - 1] = value;
        return MEMTX_OK;
    case 0x14:
        if (value != WDT_FEED) {
            break;
        }
        esp8266_wdt_reload(s);
        return MEMTX_OK;
    }
    qemu_log_mask(LOG_UNIMP, "esp8266.wdt: unsupported write at 0x%02x\n",
                  (unsigned)address);
    return MEMTX_ERROR;
}

static const MemoryRegionOps esp8266_wdt_ops = {
    .read_with_attrs = esp8266_wdt_read,
    .write_with_attrs = esp8266_wdt_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static void esp8266_wdt_reset(DeviceState *dev)
{
    Esp8266WdtState *s = ESP8266_WDT(dev);

    s->control = 0;
    s->period[0] = s->period[1] = 0;
    esp8266_wdt_reload(s);
}

static void esp8266_wdt_init(Object *obj)
{
    Esp8266WdtState *s = ESP8266_WDT(obj);

    s->timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, esp8266_wdt_expire, s);
    memory_region_init_io(&s->mmio, obj, &esp8266_wdt_ops, s,
                          "esp8266.wdt", 0x18);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->mmio);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &s->irq);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &s->reset_request);
    qdev_init_gpio_in_named(DEVICE(obj), esp8266_wdt_clock_gate,
                            "clock-gated", 1);
}

static void esp8266_wdt_finalize(Object *obj)
{
    timer_free(ESP8266_WDT(obj)->timer);
}

static const VMStateDescription esp8266_wdt_vmstate = {
    .name = TYPE_ESP8266_WDT,
    .unmigratable = true,
};

static void esp8266_wdt_class_init(ObjectClass *klass, void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_legacy_reset(dc, esp8266_wdt_reset);
    dc->vmsd = &esp8266_wdt_vmstate;
    dc->user_creatable = false;
}

static const TypeInfo esp8266_wdt_type = {
    .name = TYPE_ESP8266_WDT,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(Esp8266WdtState),
    .instance_init = esp8266_wdt_init,
    .instance_finalize = esp8266_wdt_finalize,
    .class_init = esp8266_wdt_class_init,
};

static void esp8266_wdt_register_types(void)
{
    type_register_static(&esp8266_wdt_type);
}

type_init(esp8266_wdt_register_types)

/*
 * ESP8266 DPORT interrupt gates and CPU clock selection.
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Official RTOS SDK eagle_soc.h, port.c and xtensa_vectors.S define these
 * registers. WDEV event generation and radio behavior are separate devices.
 */

#include "qemu/osdep.h"
#include "hw/misc/esp8266_dport.h"
#include "hw/irq.h"
#include "hw/qdev-clock.h"
#include "hw/qdev-properties.h"
#include "migration/vmstate.h"
#include "qemu/bitops.h"
#include "qemu/log.h"
#include "qemu/module.h"

#define WDT_CLOCK_GATED BIT(3)
#define UART0_PIN_SWAP BIT(2)

/*
 * SDK04 clockgate_watchdog(0) sets bit3; its nonzero path clears bit3.
 * esp_restart also writes 0xffff00ff and __esp_soc_restart pulses 0x7700.
 * The remaining fields/domains are not established by public documentation.
 * Their readback latch and zero bootstrap are OUR APPROXIMATION, admitted
 * only with the existing opt-in power/reset approximation. In particular,
 * 0x7700 is NOT a manufactured system-reset request: the SDK itself jumps
 * into ROM at 0x40000080 after completing the register sequence.
 */
static uint64_t esp8266_dport_peripheral_read(void *opaque, hwaddr address,
                                            unsigned size)
{
    return ESP8266_DPORT(opaque)->peripheral_control;
}

static MemTxResult esp8266_dport_peripheral_write(void *opaque, hwaddr address,
                                                 uint64_t value, unsigned size,
                                                 MemTxAttrs attrs)
{
    Esp8266DportState *s = opaque;

    if (!s->reset_approx && (value & ~WDT_CLOCK_GATED)) {
        return MEMTX_ERROR;
    }
    s->peripheral_control = value;
    qemu_set_irq(s->wdt_clock_gated, !!(value & WDT_CLOCK_GATED));
    return MEMTX_OK;
}

static uint64_t esp8266_dport_pin_swap_read(void *opaque, hwaddr address,
                                          unsigned size)
{
    return ESP8266_DPORT(opaque)->pin_swap;
}

static MemTxResult esp8266_dport_pin_swap_write(void *opaque, hwaddr address,
                                               uint64_t value, unsigned size,
                                               MemTxAttrs attrs)
{
    Esp8266DportState *s = opaque;

    /* SDK HOST_INF_SEL bit2 selects UART0 pads; char transport has no pads. */
    if (value & ~UART0_PIN_SWAP) {
        return MEMTX_ERROR;
    }
    s->pin_swap = value;
    return MEMTX_OK;
}

static const MemoryRegionOps esp8266_dport_peripheral_ops = {
    .read = esp8266_dport_peripheral_read,
    .write_with_attrs = esp8266_dport_peripheral_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static const MemoryRegionOps esp8266_dport_pin_swap_ops = {
    .read = esp8266_dport_pin_swap_read,
    .write_with_attrs = esp8266_dport_pin_swap_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static void esp8266_dport_update_irq(Esp8266DportState *s)
{
    bool level[3] = {
        (s->nmi_enable & 1) && (s->wdev_inputs & s->wdev_enable),
        (s->edge_enable & 1) && s->edge_inputs[0],
        (s->edge_enable & 2) && s->edge_inputs[1],
    };

    for (int i = 0; i < ARRAY_SIZE(s->irq); i++) {
        /* Do not create another CPU edge on an unrelated register write. */
        if (s->output_level[i] != level[i]) {
            s->output_level[i] = level[i];
            qemu_set_irq(s->irq[i], level[i]);
        }
    }
}

static void esp8266_dport_wdev_input(void *opaque, int n, int level)
{
    Esp8266DportState *s = opaque;

    if (level) {
        s->wdev_inputs |= 1U << n;
    } else {
        s->wdev_inputs &= ~(1U << n);
    }
    esp8266_dport_update_irq(s);
}

static void esp8266_dport_edge_input(void *opaque, int n, int level)
{
    Esp8266DportState *s = opaque;

    s->edge_inputs[n] = level;
    esp8266_dport_update_irq(s);
}

static uint64_t esp8266_dport_irq_read(void *opaque, hwaddr address,
                                     unsigned size)
{
    Esp8266DportState *s = opaque;

    return address ? s->edge_enable : s->nmi_enable;
}

static MemTxResult esp8266_dport_irq_write(void *opaque, hwaddr address,
                                          uint64_t value, unsigned size,
                                          MemTxAttrs attrs)
{
    Esp8266DportState *s = opaque;

    if (value & ~(address ? 3U : 1U)) {
        qemu_log_mask(LOG_UNIMP, "esp8266.dport: unsupported IRQ fields\n");
        return MEMTX_ERROR;
    }
    if (address) {
        s->edge_enable = value;
    } else {
        s->nmi_enable = value;
    }
    esp8266_dport_update_irq(s);
    return MEMTX_OK;
}

static uint64_t esp8266_dport_clock_read(void *opaque, hwaddr address,
                                       unsigned size)
{
    Esp8266DportState *s = opaque;

    return s->clock_control;
}

static MemTxResult esp8266_dport_clock_write(void *opaque, hwaddr address,
                                            uint64_t value, unsigned size,
                                            MemTxAttrs attrs)
{
    Esp8266DportState *s = opaque;

    if (value & ~1U) {
        qemu_log_mask(LOG_UNIMP, "esp8266.dport: unsupported clock fields\n");
        return MEMTX_ERROR;
    }
    s->clock_control = value;
    clock_update_hz(s->cpu_clock, value & 1 ? 160000000 : 80000000);
    return MEMTX_OK;
}

static uint64_t esp8266_dport_wdev_read(void *opaque, hwaddr address,
                                      unsigned size)
{
    Esp8266DportState *s = opaque;

    return s->wdev_enable;
}

static void esp8266_dport_wdev_write(void *opaque, hwaddr address,
                                   uint64_t value, unsigned size)
{
    Esp8266DportState *s = opaque;

    s->wdev_enable = value;
    esp8266_dport_update_irq(s);
}

static const MemoryRegionOps esp8266_dport_irq_ops = {
    .read = esp8266_dport_irq_read,
    .write_with_attrs = esp8266_dport_irq_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static const MemoryRegionOps esp8266_dport_clock_ops = {
    .read = esp8266_dport_clock_read,
    .write_with_attrs = esp8266_dport_clock_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static const MemoryRegionOps esp8266_dport_wdev_ops = {
    .read = esp8266_dport_wdev_read,
    .write = esp8266_dport_wdev_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static void esp8266_dport_reset(DeviceState *dev)
{
    Esp8266DportState *s = ESP8266_DPORT(dev);

    /* Deterministic bootstrap policy; input pins retain their source levels. */
    s->nmi_enable = 0;
    s->edge_enable = 0;
    s->wdev_enable = 0;
    s->clock_control = 0;
    s->peripheral_control = 0;
    s->pin_swap = 0;
    qemu_set_irq(s->wdt_clock_gated, 0);
    clock_update_hz(s->cpu_clock, 80000000);
    esp8266_dport_update_irq(s);
}

static void esp8266_dport_init(Object *obj)
{
    Esp8266DportState *s = ESP8266_DPORT(obj);
    DeviceState *dev = DEVICE(obj);

    s->cpu_clock = qdev_init_clock_out(dev, "cpu-clock");
    clock_set_hz(s->cpu_clock, 80000000);
    memory_region_init_io(&s->irq_mmio, obj, &esp8266_dport_irq_ops, s,
                          "esp8266.dport.irq", 8);
    memory_region_init_io(&s->clock_mmio, obj, &esp8266_dport_clock_ops, s,
                          "esp8266.dport.clock", 4);
    memory_region_init_io(&s->wdev_mmio, obj, &esp8266_dport_wdev_ops, s,
                          "esp8266.wdev.irq-enable", 4);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->irq_mmio);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->clock_mmio);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->wdev_mmio);
    memory_region_init_io(&s->peripheral_mmio, obj,
                          &esp8266_dport_peripheral_ops, s,
                          "esp8266.dport.peripheral", 4);
    memory_region_init_io(&s->pin_swap_mmio, obj,
                          &esp8266_dport_pin_swap_ops, s,
                          "esp8266.dport.pin-swap", 4);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->peripheral_mmio);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->pin_swap_mmio);
    qdev_init_gpio_out_named(dev, &s->wdt_clock_gated, "wdt-clock-gated", 1);
    for (int i = 0; i < ARRAY_SIZE(s->irq); i++) {
        sysbus_init_irq(SYS_BUS_DEVICE(obj), &s->irq[i]);
    }
    qdev_init_gpio_in_named(dev, esp8266_dport_wdev_input, "wdev", 32);
    qdev_init_gpio_in_named(dev, esp8266_dport_edge_input, "edge", 2);
}

static const VMStateDescription esp8266_dport_vmstate = {
    .name = TYPE_ESP8266_DPORT,
    .unmigratable = true,
};

static const Property esp8266_dport_properties[] = {
    DEFINE_PROP_BOOL("reset-approx", Esp8266DportState, reset_approx, false),
    DEFINE_PROP_END_OF_LIST(),
};

static void esp8266_dport_class_init(ObjectClass *klass, void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_legacy_reset(dc, esp8266_dport_reset);
    device_class_set_props(dc, esp8266_dport_properties);
    dc->vmsd = &esp8266_dport_vmstate;
    dc->user_creatable = false;
}

static const TypeInfo esp8266_dport_type = {
    .name = TYPE_ESP8266_DPORT,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(Esp8266DportState),
    .instance_init = esp8266_dport_init,
    .class_init = esp8266_dport_class_init,
};

static void esp8266_dport_register_types(void)
{
    type_register_static(&esp8266_dport_type);
}

type_init(esp8266_dport_register_types)

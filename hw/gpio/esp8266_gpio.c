/*
 * ESP8266 logical GPIO0..15, interrupts and board-sampled boot straps.
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Register fields follow TRM 1.7 appendix 1 and official gpio_register.h.
 * GPIO16/RTC, sigma-delta and analog contention/timing are separate work.
 */

#include "qemu/osdep.h"
#include "hw/gpio/esp8266_gpio.h"
#include "hw/irq.h"
#include "hw/qdev-properties.h"
#include "migration/vmstate.h"
#include "qapi/error.h"
#include "qemu/bitops.h"
#include "qemu/log.h"
#include "qemu/module.h"

#define GPIO_MASK 0xffffU
#define ENABLE_MASK 0x3fffffU
#define PIN_MASK 0x785U
#define PIN_OPEN_DRAIN BIT(2)
#define PIN_SIGMA_DELTA BIT(0)
#define PIN_WAKE_ENABLE BIT(10)

static bool esp8266_gpio_selected(Esp8266GpioState *s, unsigned pin)
{
    unsigned gpio_function = (pin == 0 || pin == 2 || pin == 4 || pin == 5) ?
                              0 : 3;

    return esp8266_iomux_gpio_function(s->iomux, pin) == gpio_function;
}

static uint32_t esp8266_gpio_inputs(Esp8266GpioState *s, uint32_t *driven)
{
    uint32_t levels = s->external_inputs & s->external_mask;
    uint32_t enable = s->enable & GPIO_MASK;

    for (int pin = 0; pin < 16; pin++) {
        uint32_t bit = 1U << pin;
        uint32_t config = esp8266_iomux_gpio_config(s->iomux, pin);

        if (!(s->external_mask & bit) && (config & BIT(7)) &&
            !(config & BIT(6))) {
            levels |= bit;
        }
        if (!esp8266_gpio_selected(s, pin) ||
            (s->pin[pin] & PIN_SIGMA_DELTA) ||
            ((s->pin[pin] & PIN_OPEN_DRAIN) && (s->out & bit))) {
            enable &= ~bit;
        }
    }
    *driven = enable;
    return ((levels & ~enable) | (s->out & enable)) & GPIO_MASK;
}

static void esp8266_gpio_update(Esp8266GpioState *s)
{
    uint32_t driven;
    uint32_t levels = esp8266_gpio_inputs(s, &driven);
    uint32_t old_levels = s->output_levels;
    uint32_t old_enabled = s->output_enabled;
    uint32_t old_wake_pins = s->wake_pins;
    uint32_t wake_pins = 0;

    for (int pin = 0; pin < 16; pin++) {
        uint32_t bit = 1U << pin;
        bool before = s->sampled & bit;
        bool after = levels & bit;
        unsigned mode = (s->pin[pin] >> 7) & 7;

        /* TRM: only active low/high levels can wake, independently of ST. */
        if ((s->pin[pin] & PIN_WAKE_ENABLE) &&
            ((mode == 4 && !after) || (mode == 5 && after))) {
            wake_pins |= bit;
        }
        if ((mode == 1 && !before && after) ||
            (mode == 2 && before && !after) ||
            (mode == 3 && before != after) ||
            (mode == 4 && !after) || (mode == 5 && after)) {
            s->status |= bit;
        }
    }
    /* Commit before callbacks, avoiding repeated changes on feedback wires. */
    s->sampled = levels;
    s->output_levels = s->out & GPIO_MASK;
    s->output_enabled = driven;
    s->wake_pins = wake_pins;
    for (int pin = 0; pin < 16; pin++) {
        uint32_t bit = 1U << pin;

        if ((old_levels ^ s->output_levels) & bit) {
            qemu_set_irq(s->output[pin], !!(s->output_levels & bit));
        }
        if ((old_enabled ^ s->output_enabled) & bit) {
            qemu_set_irq(s->output_enable[pin], !!(driven & bit));
        }
    }
    if (s->irq_asserted != !!s->status) {
        s->irq_asserted = !!s->status;
        qemu_set_irq(s->irq, s->irq_asserted);
    }
    if (!!old_wake_pins != !!wake_pins) {
        qemu_set_irq(s->wake, !!wake_pins);
    }
}

static void esp8266_gpio_input(void *opaque, int pin, int level)
{
    Esp8266GpioState *s = opaque;
    uint32_t bit = 1U << pin;
    uint32_t inputs = s->external_inputs;
    uint32_t mask = s->external_mask;

    /* Negative level releases the external driver for pull/open-drain tests. */
    if (level < 0) {
        mask &= ~bit;
    } else {
        mask |= bit;
        inputs = level ? inputs | bit : inputs & ~bit;
    }
    if (inputs != s->external_inputs || mask != s->external_mask) {
        s->external_inputs = inputs;
        s->external_mask = mask;
        esp8266_gpio_update(s);
    }
}

static void esp8266_gpio_iomux_changed(void *opaque, int pin, int level)
{
    esp8266_gpio_update(ESP8266_GPIO(opaque));
}

static uint64_t esp8266_gpio_read(void *opaque, hwaddr address, unsigned size)
{
    Esp8266GpioState *s = opaque;

    switch (address) {
    case 0x00:
        return s->out;
    case 0x0c:
        return s->enable;
    case 0x18:
        return s->sampled | (s->strapping << 16);
    case 0x1c:
        return s->status;
    default:
        if (address >= 0x28) {
            return s->pin[(address - 0x28) / 4];
        }
        qemu_log_mask(LOG_GUEST_ERROR,
                      "esp8266.gpio: read of write-only register\n");
        return 0;
    }
}

static void esp8266_gpio_write(void *opaque, hwaddr address,
                               uint64_t value, unsigned size)
{
    Esp8266GpioState *s = opaque;

    switch (address) {
    case 0x00:
        s->out = value;
        break;
    case 0x04:
        s->out |= value & GPIO_MASK;
        break;
    case 0x08:
        s->out &= ~(value & GPIO_MASK);
        break;
    case 0x0c:
        s->enable = value & ENABLE_MASK;
        break;
    case 0x10:
        s->enable |= value & GPIO_MASK;
        break;
    case 0x14:
        s->enable &= ~(value & GPIO_MASK);
        break;
    case 0x1c:
        s->status = value & GPIO_MASK;
        break;
    case 0x20:
        s->status |= value & GPIO_MASK;
        break;
    case 0x24:
        s->status &= ~(value & GPIO_MASK);
        break;
    default:
        if (address >= 0x28) {
            s->pin[(address - 0x28) / 4] = value & PIN_MASK;
            if (value & ~PIN_MASK) {
                qemu_log_mask(LOG_UNIMP,
                              "esp8266.gpio: unsupported pin fields\n");
            }
            if (value & PIN_SIGMA_DELTA) {
                qemu_log_mask(LOG_UNIMP,
                              "esp8266.gpio: sigma-delta output unmodeled\n");
            }
        } else {
            qemu_log_mask(LOG_GUEST_ERROR,
                          "esp8266.gpio: write to input register\n");
        }
    }
    esp8266_gpio_update(s);
}

static const MemoryRegionOps esp8266_gpio_ops = {
    .read = esp8266_gpio_read,
    .write = esp8266_gpio_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static void esp8266_gpio_reset(DeviceState *dev)
{
    Esp8266GpioState *s = ESP8266_GPIO(dev);
    uint32_t driven;
    uint32_t inputs;

    s->out = 0;
    s->enable = 0;
    s->status = 0;
    memset(s->pin, 0, sizeof(s->pin));
    inputs = esp8266_gpio_inputs(s, &driven);
    /* Official boot-mode bit order is [GPIO15, GPIO0, GPIO2]. */
    s->strapping = ((inputs >> 13) & 4) | ((inputs & 1) << 1) |
                   ((inputs >> 2) & 1);
    esp8266_gpio_update(s);
}

static void esp8266_gpio_realize(DeviceState *dev, Error **errp)
{
    Esp8266GpioState *s = ESP8266_GPIO(dev);

    if (!s->iomux) {
        error_setg(errp, "esp8266.gpio: an IOMUX link is required");
        return;
    }
    if ((s->initial_inputs | s->initial_input_mask) & ~GPIO_MASK) {
        error_setg(errp, "esp8266.gpio: initial inputs must fit GPIO0..15");
        return;
    }
    s->external_inputs = s->initial_inputs;
    s->external_mask = s->initial_input_mask;
}

static void esp8266_gpio_init(Object *obj)
{
    Esp8266GpioState *s = ESP8266_GPIO(obj);

    memory_region_init_io(&s->mmio, obj, &esp8266_gpio_ops, s,
                          TYPE_ESP8266_GPIO, ESP8266_GPIO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->mmio);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &s->irq);
    qdev_init_gpio_in_named(DEVICE(obj), esp8266_gpio_input, "pin", 16);
    qdev_init_gpio_in_named(DEVICE(obj), esp8266_gpio_iomux_changed,
                            "iomux-changed", 16);
    qdev_init_gpio_out_named(DEVICE(obj), s->output, "out", 16);
    qdev_init_gpio_out_named(DEVICE(obj), s->output_enable, "oe", 16);
    qdev_init_gpio_out_named(DEVICE(obj), &s->wake, "wake", 1);
    object_property_add_uint32_ptr(obj, "input-levels", &s->sampled,
                                   OBJ_PROP_FLAG_READ);
    object_property_add_uint32_ptr(obj, "output-levels", &s->output_levels,
                                   OBJ_PROP_FLAG_READ);
    object_property_add_uint32_ptr(obj, "output-enabled", &s->output_enabled,
                                   OBJ_PROP_FLAG_READ);
    object_property_add_uint32_ptr(obj, "wake-pins", &s->wake_pins,
                                   OBJ_PROP_FLAG_READ);
}

static const Property esp8266_gpio_properties[] = {
    DEFINE_PROP_UINT32("initial-inputs", Esp8266GpioState, initial_inputs, 0),
    DEFINE_PROP_UINT32("initial-input-mask", Esp8266GpioState,
                       initial_input_mask, 0),
    DEFINE_PROP_LINK("iomux", Esp8266GpioState, iomux, TYPE_ESP8266_IOMUX,
                     Esp8266IomuxState *),
    DEFINE_PROP_END_OF_LIST(),
};

static const VMStateDescription esp8266_gpio_vmstate = {
    .name = TYPE_ESP8266_GPIO,
    .unmigratable = true,
};

static void esp8266_gpio_class_init(ObjectClass *klass, void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = esp8266_gpio_realize;
    device_class_set_legacy_reset(dc, esp8266_gpio_reset);
    device_class_set_props(dc, esp8266_gpio_properties);
    dc->vmsd = &esp8266_gpio_vmstate;
    dc->user_creatable = false;
}

static const TypeInfo esp8266_gpio_type = {
    .name = TYPE_ESP8266_GPIO,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(Esp8266GpioState),
    .instance_init = esp8266_gpio_init,
    .class_init = esp8266_gpio_class_init,
};

static void esp8266_gpio_register_types(void)
{
    type_register_static(&esp8266_gpio_type);
}

type_init(esp8266_gpio_register_types)

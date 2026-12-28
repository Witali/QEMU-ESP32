/*
 * ESP8266 IOMUX configuration latches and function-selector state.
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Fields/pad addresses follow ESP8266 TRM 1.7 and the official RTOS SDK's
 * pin_mux_register.h. Electrical pad routing and sleep effects are not yet
 * modeled; this device does not manufacture boot/ready status.
 */

#include "qemu/osdep.h"
#include "hw/misc/esp8266_iomux.h"
#include "hw/irq.h"
#include "migration/vmstate.h"
#include "qemu/log.h"
#include "qemu/module.h"

#define CONFIG_MASK 0x300U
#define PAD_MASK    0x1ffU

/* Register order, excluding CONF_U; GPIO16 belongs to the separate RTC. */
static const uint8_t pad_gpio[] = {
    12, 13, 14, 15, 3, 1, 6, 7, 8, 9, 10, 11, 0, 2, 4, 5,
};

uint32_t esp8266_iomux_gpio_config(Esp8266IomuxState *s, unsigned gpio)
{
    assert(gpio < ARRAY_SIZE(s->function));
    for (int i = 0; i < ARRAY_SIZE(pad_gpio); i++) {
        if (pad_gpio[i] == gpio) {
            return s->pads[i];
        }
    }
    g_assert_not_reached();
}

unsigned esp8266_iomux_gpio_function(Esp8266IomuxState *s, unsigned gpio)
{
    assert(gpio < ARRAY_SIZE(s->function));
    return s->function[gpio];
}

static uint64_t esp8266_iomux_read(void *opaque, hwaddr address, unsigned size)
{
    Esp8266IomuxState *s = opaque;

    return address == 0 ? s->config : s->pads[address / 4 - 1];
}

static void esp8266_iomux_write(void *opaque, hwaddr address,
                                uint64_t value, unsigned size)
{
    Esp8266IomuxState *s = opaque;
    uint32_t mask = address == 0 ? CONFIG_MASK : PAD_MASK;

    if (value & ~mask) {
        qemu_log_mask(LOG_UNIMP,
                      "esp8266.iomux: unsupported bits at offset 0x%x\n",
                      (unsigned)address);
    }
    if (address == 0) {
        s->config = value & mask;
    } else {
        unsigned index = address / 4 - 1;
        uint32_t pad = value & mask;

        s->pads[index] = pad;
        /* Function bit 2 lives at pad bit 8, apart from bits 4-5. */
        s->function[pad_gpio[index]] = ((pad >> 4) & 3) | ((pad >> 6) & 4);
        qemu_set_irq(s->config_changed[pad_gpio[index]], 1);
    }
}

static const MemoryRegionOps esp8266_iomux_ops = {
    .read = esp8266_iomux_read,
    .write = esp8266_iomux_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static void esp8266_iomux_reset(DeviceState *dev)
{
    Esp8266IomuxState *s = ESP8266_IOMUX(dev);

    /* Zero configuration; silicon pull/reset bias is still unqualified. */
    s->config = 0;
    memset(s->pads, 0, sizeof(s->pads));
    memset(s->function, 0, sizeof(s->function));
    for (int gpio = 0; gpio < ARRAY_SIZE(s->function); gpio++) {
        qemu_set_irq(s->config_changed[gpio], 1);
    }
}

static void esp8266_iomux_init(Object *obj)
{
    Esp8266IomuxState *s = ESP8266_IOMUX(obj);

    memory_region_init_io(&s->mmio, obj, &esp8266_iomux_ops, s,
                          TYPE_ESP8266_IOMUX, ESP8266_IOMUX_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->mmio);
    qdev_init_gpio_out_named(DEVICE(obj), s->config_changed,
                             "config-changed", ARRAY_SIZE(s->function));
    for (int gpio = 0; gpio < ARRAY_SIZE(s->function); gpio++) {
        g_autofree char *name = g_strdup_printf("gpio%d-function", gpio);

        object_property_add_uint32_ptr(obj, name, &s->function[gpio],
                                       OBJ_PROP_FLAG_READ);
    }
}

static const VMStateDescription esp8266_iomux_vmstate = {
    .name = TYPE_ESP8266_IOMUX,
    .unmigratable = true,
};

static void esp8266_iomux_class_init(ObjectClass *klass, void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_legacy_reset(dc, esp8266_iomux_reset);
    dc->vmsd = &esp8266_iomux_vmstate;
    dc->user_creatable = false;
}

static const TypeInfo esp8266_iomux_type = {
    .name = TYPE_ESP8266_IOMUX,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(Esp8266IomuxState),
    .instance_init = esp8266_iomux_init,
    .class_init = esp8266_iomux_class_init,
};

static void esp8266_iomux_register_types(void)
{
    type_register_static(&esp8266_iomux_type);
}

type_init(esp8266_iomux_register_types)

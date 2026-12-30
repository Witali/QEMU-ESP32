/* SPDX-License-Identifier: GPL-2.0-only */

/*
 * NXP PCF8574 8-port I2C GPIO expansion chip.
 * Copyright (c) 2024 KNS Group (YADRO).
 * Written by Dmitrii Sharikhin <d.sharikhin@yadro.com>
 */

#include "qemu/osdep.h"
#include "hw/i2c/i2c.h"
#include "hw/gpio/pcf8574.h"
#include "hw/irq.h"
#include "hw/qdev-properties.h"
#include "migration/vmstate.h"
#include "qapi/error.h"
#include "qemu/log.h"
#include "qemu/module.h"
#include "qom/object.h"

/*
 * PCF8574 and compatible chips incorporate quasi-bidirectional
 * IO. Electrically it means that device sustain pull-up to line
 * unless IO port is configured as output _and_ driven low.
 *
 * IO access is implemented as simple I2C single-byte read
 * or write operation. So, to configure line to input user write 1
 * to corresponding bit. To configure line to output and drive it low
 * user write 0 to corresponding bit.
 *
 * In essence, user can think of quasi-bidirectional IO as
 * open-drain line, except presence of builtin rising edge acceleration
 * embedded in PCF8574 IC
 *
 * PCF8574 has interrupt request line, which is being pulled down when
 * port line state differs from last read. Port read operation clears
 * state and INT line returns to high state via pullup.
 */

OBJECT_DECLARE_SIMPLE_TYPE(PCF8574State, PCF8574)

#define PORTS_COUNT (8)

typedef enum PCF8574Variant {
    PCF8574_VARIANT_AUTO,
    PCF8574_VARIANT_STANDARD,
    PCF8574_VARIANT_A,
} PCF8574Variant;

static const QEnumLookup pcf8574_variant_lookup = {
    .array = (const char *const[]) { "auto", "pcf8574", "pcf8574a" },
    .size = 3,
};
static PropertyInfo pcf8574_variant_info;

struct PCF8574State {
    I2CSlave parent_obj;
    OnOffAuto a0, a1, a2;
    PCF8574Variant variant;
    uint8_t  lastrq;     /* Last requested state. If changed - assert irq */
    uint8_t  input;      /* external electrical line state */
    uint8_t  output;     /* Pull-up (1) or drive low (0) on bit */
    qemu_irq handler[PORTS_COUNT];
    qemu_irq intrq;      /* External irq request */
};

static bool pcf8574_prepare_address(I2CSlave *dev, Error **errp)
{
    PCF8574State *s = PCF8574(dev);
    const OnOffAuto straps[] = { s->a0, s->a1, s->a2 };
    static const char *const names[] = { "a0", "a1", "a2" };
    uint8_t base = 0x20;

    switch (s->variant) {
    case PCF8574_VARIANT_AUTO:
        if (dev->address_explicit) {
            if (dev->address >= 0x38 && dev->address <= 0x3f) {
                base = 0x38;
            } else if (dev->address < 0x20 || dev->address > 0x27) {
                error_setg(errp, "I2C address 0x%02x is outside the permitted "
                           "PCF8574 ranges 0x20..0x27 and 0x38..0x3f",
                           dev->address);
                return false;
            }
        }
        break;
    case PCF8574_VARIANT_STANDARD:
        break;
    case PCF8574_VARIANT_A:
        base = 0x38;
        break;
    default:
        error_setg(errp, "Invalid PCF8574 variant");
        return false;
    }
    return i2c_slave_resolve_address(dev, base, straps, names,
                                     ARRAY_SIZE(straps), errp);
}

static const Property pcf8574_properties[] = {
    DEFINE_PROP_ON_OFF_AUTO("a0", PCF8574State, a0, ON_OFF_AUTO_AUTO),
    DEFINE_PROP_ON_OFF_AUTO("a1", PCF8574State, a1, ON_OFF_AUTO_AUTO),
    DEFINE_PROP_ON_OFF_AUTO("a2", PCF8574State, a2, ON_OFF_AUTO_AUTO),
    DEFINE_PROP_SIGNED("variant", PCF8574State, variant, PCF8574_VARIANT_AUTO,
                       pcf8574_variant_info, PCF8574Variant),
    DEFINE_PROP_END_OF_LIST(),
};

static void pcf8574_reset(DeviceState *dev)
{
    PCF8574State *s = PCF8574(dev);
    s->lastrq = MAKE_64BIT_MASK(0, PORTS_COUNT);
    s->input  = MAKE_64BIT_MASK(0, PORTS_COUNT);
    s->output = MAKE_64BIT_MASK(0, PORTS_COUNT);
}

static inline uint8_t pcf8574_line_state(PCF8574State *s)
{
    /* we driving line low or external circuit does that */
    return s->input & s->output;
}

static uint8_t pcf8574_rx(I2CSlave *i2c)
{
    PCF8574State *s = PCF8574(i2c);
    uint8_t linestate = pcf8574_line_state(s);
    if (s->lastrq != linestate) {
        s->lastrq = linestate;
        if (s->intrq) {
            qemu_set_irq(s->intrq, 1);
        }
    }
    return linestate;
}

static int pcf8574_tx(I2CSlave *i2c, uint8_t data)
{
    PCF8574State *s = PCF8574(i2c);
    uint8_t prev;
    uint8_t diff;
    uint8_t actual;
    int line = 0;

    prev = pcf8574_line_state(s);
    s->output = data;
    actual = pcf8574_line_state(s);

    for (diff = (actual ^ prev); diff; diff &= ~(1 << line)) {
        line = ctz32(diff);
        if (s->handler[line]) {
            qemu_set_irq(s->handler[line], (actual >> line) & 1);
        }
    }

    if (s->intrq) {
        qemu_set_irq(s->intrq, actual == s->lastrq);
    }

    return 0;
}

static const VMStateDescription vmstate_pcf8574 = {
    .name               = "pcf8574",
    .version_id         = 0,
    .minimum_version_id = 0,
    .fields = (VMStateField[]) {
        VMSTATE_I2C_SLAVE(parent_obj, PCF8574State),
        VMSTATE_UINT8(lastrq, PCF8574State),
        VMSTATE_UINT8(input,  PCF8574State),
        VMSTATE_UINT8(output, PCF8574State),
        VMSTATE_END_OF_LIST()
    }
};

static void pcf8574_gpio_set(void *opaque, int line, int level)
{
    PCF8574State *s = (PCF8574State *) opaque;
    assert(line >= 0 && line < ARRAY_SIZE(s->handler));

    if (level) {
        s->input |=  (1 << line);
    } else {
        s->input &= ~(1 << line);
    }

    if (pcf8574_line_state(s) != s->lastrq && s->intrq) {
        qemu_set_irq(s->intrq, 0);
    }
}

static void pcf8574_realize(DeviceState *dev, Error **errp)
{
    PCF8574State *s = PCF8574(dev);

    qdev_init_gpio_in(dev, pcf8574_gpio_set, ARRAY_SIZE(s->handler));
    qdev_init_gpio_out(dev, s->handler, ARRAY_SIZE(s->handler));
    qdev_init_gpio_out_named(dev, &s->intrq, "nINT", 1);
}

static void pcf8574_class_init(ObjectClass *klass, void *data)
{
    DeviceClass   *dc = DEVICE_CLASS(klass);
    I2CSlaveClass *k  = I2C_SLAVE_CLASS(klass);

    pcf8574_variant_info = qdev_prop_enum;
    pcf8574_variant_info.name = "PCF8574Variant";
    pcf8574_variant_info.enum_table = &pcf8574_variant_lookup;
    device_class_set_props(dc, pcf8574_properties);
    k->prepare_address = pcf8574_prepare_address;
    k->recv     = pcf8574_rx;
    k->send     = pcf8574_tx;
    dc->realize = pcf8574_realize;
    device_class_set_legacy_reset(dc, pcf8574_reset);
    dc->vmsd    = &vmstate_pcf8574;
}

static const TypeInfo pcf8574_infos[] = {
    {
        .name          = TYPE_PCF8574,
        .parent        = TYPE_I2C_SLAVE,
        .instance_size = sizeof(PCF8574State),
        .class_init    = pcf8574_class_init,
    }
};

DEFINE_TYPES(pcf8574_infos);

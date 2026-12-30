/* SPDX-License-Identifier: GPL-2.0-or-later */
/* PCF8575 quasi-bidirectional 16-bit I2C port expander. */

#include "qemu/osdep.h"
#include "hw/gpio/pcf8575.h"
#include "hw/i2c/i2c.h"
#include "hw/irq.h"
#include "hw/qdev-properties.h"
#include "migration/vmstate.h"
#include "qemu/bitops.h"
#include "qemu/module.h"

OBJECT_DECLARE_SIMPLE_TYPE(PCF8575State, PCF8575)

struct PCF8575State {
    I2CSlave parent_obj;
    OnOffAuto a0, a1, a2;
    uint16_t input;      /* External levels, high when released */
    uint16_t latch;      /* Zero drives low, one releases the pin */
    uint8_t pending;     /* First byte of an incomplete write */
    bool port1;
    qemu_irq pins[16];
};

static bool pcf8575_prepare_address(I2CSlave *dev, Error **errp)
{
    PCF8575State *s = PCF8575(dev);
    const OnOffAuto straps[] = { s->a0, s->a1, s->a2 };
    static const char *const names[] = { "a0", "a1", "a2" };

    return i2c_slave_resolve_address(dev, 0x20, straps, names,
                                     ARRAY_SIZE(straps), errp);
}

static const Property pcf8575_properties[] = {
    DEFINE_PROP_ON_OFF_AUTO("a0", PCF8575State, a0, ON_OFF_AUTO_AUTO),
    DEFINE_PROP_ON_OFF_AUTO("a1", PCF8575State, a1, ON_OFF_AUTO_AUTO),
    DEFINE_PROP_ON_OFF_AUTO("a2", PCF8575State, a2, ON_OFF_AUTO_AUTO),
    DEFINE_PROP_END_OF_LIST(),
};

static void pcf8575_set_levels(PCF8575State *s, uint16_t input, uint16_t latch)
{
    uint16_t levels = input & latch;
    uint16_t changed = (s->input & s->latch) ^ levels;

    s->input = input;
    s->latch = latch;
    while (changed) {
        int pin = ctz32(changed);

        qemu_set_irq(s->pins[pin], (levels >> pin) & 1);
        changed &= changed - 1;
    }
}

static int pcf8575_event(I2CSlave *i2c, enum i2c_event event)
{
    PCF8575State *s = PCF8575(i2c);

    /* A new address phase always starts at port 0, even after a short write. */
    if (event == I2C_START_RECV || event == I2C_START_SEND) {
        s->port1 = false;
    }
    return 0;
}

static int pcf8575_send(I2CSlave *i2c, uint8_t byte)
{
    PCF8575State *s = PCF8575(i2c);

    /* Both ports change together only after the second byte of each pair. */
    if (s->port1) {
        pcf8575_set_levels(s, s->input, s->pending | (byte << 8));
    } else {
        s->pending = byte;
    }
    s->port1 = !s->port1;
    return 0;
}

static uint8_t pcf8575_recv(I2CSlave *i2c)
{
    PCF8575State *s = PCF8575(i2c);
    uint16_t levels = s->input & s->latch;
    uint8_t byte = s->port1 ? levels >> 8 : levels;

    s->port1 = !s->port1;
    return byte;
}

static void pcf8575_set_input(void *opaque, int pin, int level)
{
    PCF8575State *s = opaque;

    pcf8575_set_levels(s, deposit32(s->input, pin, 1, !!level), s->latch);
}

static void pcf8575_reset(DeviceState *dev)
{
    PCF8575State *s = PCF8575(dev);

    s->port1 = false;
    s->pending = 0;
    pcf8575_set_levels(s, UINT16_MAX, UINT16_MAX);
}

static void pcf8575_init(Object *obj)
{
    PCF8575State *s = PCF8575(obj);

    qdev_init_gpio_in(DEVICE(obj), pcf8575_set_input, ARRAY_SIZE(s->pins));
    qdev_init_gpio_out(DEVICE(obj), s->pins, ARRAY_SIZE(s->pins));
}

static const VMStateDescription vmstate_pcf8575 = {
    .name = TYPE_PCF8575,
    .version_id = 1,
    .minimum_version_id = 1,
    .fields = (const VMStateField[]) {
        VMSTATE_I2C_SLAVE(parent_obj, PCF8575State),
        VMSTATE_UINT16(input, PCF8575State),
        VMSTATE_UINT16(latch, PCF8575State),
        VMSTATE_UINT8(pending, PCF8575State),
        VMSTATE_BOOL(port1, PCF8575State),
        VMSTATE_END_OF_LIST()
    },
};

static void pcf8575_class_init(ObjectClass *klass, void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);
    I2CSlaveClass *i2c = I2C_SLAVE_CLASS(klass);

    i2c->prepare_address = pcf8575_prepare_address;
    device_class_set_props(dc, pcf8575_properties);
    i2c->event = pcf8575_event;
    i2c->send = pcf8575_send;
    i2c->recv = pcf8575_recv;
    device_class_set_legacy_reset(dc, pcf8575_reset);
    dc->vmsd = &vmstate_pcf8575;
}

static const TypeInfo pcf8575_types[] = {
    {
        .name = TYPE_PCF8575,
        .parent = TYPE_I2C_SLAVE,
        .instance_size = sizeof(PCF8575State),
        .instance_init = pcf8575_init,
        .class_init = pcf8575_class_init,
    },
};

DEFINE_TYPES(pcf8575_types)

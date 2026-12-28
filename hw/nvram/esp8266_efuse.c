/*
 * ESP8266 readonly virtual factory identity, legacy 24-bit MAC suffix profile.
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Layout: official SDK efuse_register.h, system_api.c and ESP8266 esptool.
 * No physical fuse contents, programming, secret or security-key state.
 */

#include "qemu/osdep.h"
#include "hw/nvram/esp8266_efuse.h"
#include "hw/qdev-properties.h"
#include "migration/vmstate.h"
#include "qapi/error.h"
#include "qemu/log.h"
#include "qemu/module.h"

static uint64_t esp8266_efuse_read(void *opaque, hwaddr address, unsigned size)
{
    Esp8266EfuseState *s = opaque;

    return s->words[address / 4];
}

static MemTxResult esp8266_efuse_write(void *opaque, hwaddr address,
                                     uint64_t value, unsigned size,
                                     MemTxAttrs attrs)
{
    qemu_log_mask(LOG_GUEST_ERROR, "esp8266.efuse: readonly identity write\n");
    return MEMTX_ERROR;
}

static const MemoryRegionOps esp8266_efuse_ops = {
    .read = esp8266_efuse_read,
    .write_with_attrs = esp8266_efuse_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static void esp8266_efuse_realize(DeviceState *dev, Error **errp)
{
    Esp8266EfuseState *s = ESP8266_EFUSE(dev);

    if (s->chip_id > 0xffffff) {
        error_setg(errp, "esp8266.efuse: chip-id must fit 24 bits");
        return;
    }
    memset(s->words, 0, sizeof(s->words));
    s->words[0] = (s->chip_id & 0xff) << 24;
    s->words[1] = s->chip_id >> 8;
    s->words[2] = 1U << 13; /* GPIO0/2/4/5 pads. */
    /* Type1, 32-pin ESP8266EX; legacy vendor OUI selected by SDK/esptool. */
}

static void esp8266_efuse_init(Object *obj)
{
    Esp8266EfuseState *s = ESP8266_EFUSE(obj);

    memory_region_init_io(&s->mmio, obj, &esp8266_efuse_ops, s,
                          TYPE_ESP8266_EFUSE, sizeof(s->words));
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->mmio);
}

static const Property esp8266_efuse_properties[] = {
    DEFINE_PROP_UINT32("chip-id", Esp8266EfuseState, chip_id, 0x123456),
    DEFINE_PROP_END_OF_LIST(),
};

static const VMStateDescription esp8266_efuse_vmstate = {
    .name = TYPE_ESP8266_EFUSE,
    .unmigratable = true,
};

static void esp8266_efuse_class_init(ObjectClass *klass, void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = esp8266_efuse_realize;
    device_class_set_props(dc, esp8266_efuse_properties);
    dc->vmsd = &esp8266_efuse_vmstate;
    dc->user_creatable = false;
}

static const TypeInfo esp8266_efuse_type = {
    .name = TYPE_ESP8266_EFUSE,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(Esp8266EfuseState),
    .instance_init = esp8266_efuse_init,
    .class_init = esp8266_efuse_class_init,
};

static void esp8266_efuse_register_types(void)
{
    type_register_static(&esp8266_efuse_type);
}

type_init(esp8266_efuse_register_types)

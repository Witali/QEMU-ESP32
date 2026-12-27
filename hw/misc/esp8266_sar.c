/*
 * ESP8266 SAR-region ROM clear observation, not an analog peripheral model.
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * The retained ROM's SelectSpiFunction writes zero to 0x60000d48. Public
 * headers do not define this register. Strict mode rejects all accesses;
 * an explicit experimental option admits only that observed write shape.
 */

#include "qemu/osdep.h"
#include "hw/misc/esp8266_sar.h"
#include "hw/qdev-properties.h"
#include "migration/vmstate.h"
#include "qemu/log.h"
#include "qemu/module.h"

static MemTxResult esp8266_sar_read(void *opaque, hwaddr address,
                                  uint64_t *value, unsigned size,
                                  MemTxAttrs attrs)
{
    *value = 0;
    return MEMTX_ERROR;
}

static MemTxResult esp8266_sar_write(void *opaque, hwaddr address,
                                   uint64_t value, unsigned size,
                                   MemTxAttrs attrs)
{
    Esp8266SarState *s = opaque;

    if (!s->allow_rom_clear || value != 0) {
        return MEMTX_ERROR;
    }
    if (s->observed_clears != UINT32_MAX) {
        s->observed_clears++;
    }
    qemu_log_mask(LOG_UNIMP,
                  "esp8266.sar: observed ROM clear accepted (experimental)\n");
    return MEMTX_OK;
}

static const MemoryRegionOps esp8266_sar_ops = {
    .read_with_attrs = esp8266_sar_read,
    .write_with_attrs = esp8266_sar_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static void esp8266_sar_reset(DeviceState *dev)
{
    ESP8266_SAR(dev)->observed_clears = 0;
}

static void esp8266_sar_init(Object *obj)
{
    Esp8266SarState *s = ESP8266_SAR(obj);

    memory_region_init_io(&s->mmio, obj, &esp8266_sar_ops, s,
                          TYPE_ESP8266_SAR, 4);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->mmio);
    object_property_add_uint32_ptr(obj, "observed-clears", &s->observed_clears,
                                   OBJ_PROP_FLAG_READ);
}

static const Property esp8266_sar_properties[] = {
    DEFINE_PROP_BOOL("allow-rom-clear", Esp8266SarState,
                     allow_rom_clear, false),
    DEFINE_PROP_END_OF_LIST(),
};

static const VMStateDescription esp8266_sar_vmstate = {
    .name = TYPE_ESP8266_SAR,
    .unmigratable = true,
};

static void esp8266_sar_class_init(ObjectClass *klass, void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_legacy_reset(dc, esp8266_sar_reset);
    device_class_set_props(dc, esp8266_sar_properties);
    dc->vmsd = &esp8266_sar_vmstate;
    dc->user_creatable = false;
}

static const TypeInfo esp8266_sar_type = {
    .name = TYPE_ESP8266_SAR,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(Esp8266SarState),
    .instance_init = esp8266_sar_init,
    .class_init = esp8266_sar_class_init,
};

static void esp8266_sar_register_types(void)
{
    type_register_static(&esp8266_sar_type);
}

type_init(esp8266_sar_register_types)

/*
 * ESP8266 SDK PHY configuration and optional synthetic BB sample input.
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * The supplied v3.4 SDK phy_reg_default() selects these two encodings using
 * eFuse word2 bits13/15. Individual bit meanings remain unqualified.
 *
 * OUR APPROXIMATION: phy_get_bb_evm() reads 0x60009800 and returns bits28:16.
 * The optional sdk-bb-sample is a static external input with unknown physical
 * meaning, not a calibrated EVM/RF measurement or a hardware reset value.
 * No ready/valid indication, capture timing or SAR-pulse coupling is modeled.
 * The input is configuration, persists through reset and is rejected by
 * default. All other bits read as zero by model policy only.
 */

#include "qemu/osdep.h"
#include "hw/misc/esp8266_phy.h"
#include "hw/qdev-properties.h"
#include "migration/vmstate.h"
#include "qapi/error.h"
#include "qemu/log.h"
#include "qemu/module.h"

#define SDK_PHY_DEFAULT 0xeab4d027U
#define SDK_PHY_TYPE2_EXTRA_PADS 0xe690a568U
#define SDK_BB_SAMPLE_MASK 0x1fffU
#define SDK_BB_SAMPLE_SHIFT 16

static MemTxResult esp8266_phy_sample_read(void *opaque, hwaddr address,
                                         uint64_t *value, unsigned size,
                                         MemTxAttrs attrs)
{
    Esp8266PhyConfigState *s = opaque;

    *value = 0;
    if (!s->bb_sample_approx || address != 0 || size != 4) {
        return MEMTX_ERROR;
    }
    *value = (uint64_t)s->sdk_bb_sample << SDK_BB_SAMPLE_SHIFT;
    return MEMTX_OK;
}

static MemTxResult esp8266_phy_sample_write(void *opaque, hwaddr address,
                                          uint64_t value, unsigned size,
                                          MemTxAttrs attrs)
{
    /* A guest write cannot change the configured external input. */
    return MEMTX_ERROR;
}

static const MemoryRegionOps esp8266_phy_sample_ops = {
    .read_with_attrs = esp8266_phy_sample_read,
    .write_with_attrs = esp8266_phy_sample_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static uint64_t esp8266_phy_read(void *opaque, hwaddr address, unsigned size)
{
    return ESP8266_PHY_CONFIG(opaque)->config;
}

static MemTxResult esp8266_phy_write(void *opaque, hwaddr address,
                                   uint64_t value, unsigned size,
                                   MemTxAttrs attrs)
{
    Esp8266PhyConfigState *s = opaque;

    if (value != SDK_PHY_DEFAULT && value != SDK_PHY_TYPE2_EXTRA_PADS) {
        qemu_log_mask(LOG_UNIMP, "esp8266.phy: unknown configuration word\n");
        return MEMTX_ERROR;
    }
    s->config = value;
    return MEMTX_OK;
}

static const MemoryRegionOps esp8266_phy_ops = {
    .read = esp8266_phy_read,
    .write_with_attrs = esp8266_phy_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static void esp8266_phy_reset(DeviceState *dev)
{
    /* Deterministic model policy; a physical cold value is not established. */
    ESP8266_PHY_CONFIG(dev)->config = 0;
}

static void esp8266_phy_realize(DeviceState *dev, Error **errp)
{
    Esp8266PhyConfigState *s = ESP8266_PHY_CONFIG(dev);

    if (s->sdk_bb_sample & ~SDK_BB_SAMPLE_MASK) {
        error_setg(errp, "esp8266.phy-config: sdk-bb-sample must fit 13 bits");
        return;
    }
    /* Default mode retains the previously unmapped guest access. */
    memory_region_set_enabled(&s->sdk_bb_sample_mmio, s->bb_sample_approx);
}

static void esp8266_phy_init(Object *obj)
{
    Esp8266PhyConfigState *s = ESP8266_PHY_CONFIG(obj);

    memory_region_init_io(&s->mmio, obj, &esp8266_phy_ops, s,
                          TYPE_ESP8266_PHY_CONFIG, 4);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->mmio);
    memory_region_init_io(&s->sdk_bb_sample_mmio, obj, &esp8266_phy_sample_ops,
                          s, TYPE_ESP8266_PHY_CONFIG ".sdk-bb-sample", 4);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->sdk_bb_sample_mmio);
}

static const Property esp8266_phy_properties[] = {
    DEFINE_PROP_BOOL("bb-sample-approx", Esp8266PhyConfigState,
                     bb_sample_approx, false),
    DEFINE_PROP_UINT32("sdk-bb-sample", Esp8266PhyConfigState,
                       sdk_bb_sample, 0),
    DEFINE_PROP_END_OF_LIST(),
};

static const VMStateDescription esp8266_phy_vmstate = {
    .name = TYPE_ESP8266_PHY_CONFIG,
    .unmigratable = true,
};

static void esp8266_phy_class_init(ObjectClass *klass, void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_legacy_reset(dc, esp8266_phy_reset);
    dc->realize = esp8266_phy_realize;
    device_class_set_props(dc, esp8266_phy_properties);
    dc->vmsd = &esp8266_phy_vmstate;
    dc->user_creatable = false;
}

static const TypeInfo esp8266_phy_type = {
    .name = TYPE_ESP8266_PHY_CONFIG,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(Esp8266PhyConfigState),
    .instance_init = esp8266_phy_init,
    .class_init = esp8266_phy_class_init,
};

static void esp8266_phy_register_types(void)
{
    type_register_static(&esp8266_phy_type);
}

type_init(esp8266_phy_register_types)

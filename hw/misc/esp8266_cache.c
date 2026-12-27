/*
 * ESP8266 read-only flash/cache address mapping.
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Mapping fields follow the official ESP8266 RTOS SDK spi_register.h and
 * spi_flash_cache2phys(). This first device loads an immutable image; it does
 * not implement SPI commands, cache-fill timing or writable-flash coherency.
 */

#include "qemu/osdep.h"
#include "hw/misc/esp8266_cache.h"
#include "hw/qdev-properties.h"
#include "hw/qdev-properties-system.h"
#include "migration/vmstate.h"
#include "qapi/error.h"
#include "qemu/host-utils.h"
#include "qemu/log.h"
#include "qemu/module.h"
#include "sysemu/block-backend.h"

#define CACHE_FLUSH      BIT(0)
#define CACHE_FLUSH_DONE BIT(1)
#define CACHE_ENABLE     BIT(8)
#define CACHE_SEGMENT    (3U << 16)
#define CACHE_MAP_2M     BIT(24)
#define CACHE_MAP_HIGH   BIT(25)
#define CACHE_FIELDS     (CACHE_ENABLE | CACHE_SEGMENT | CACHE_MAP_2M | \
                          CACHE_MAP_HIGH)
#define CACHE_1M         0x100000

static void esp8266_cache_update(Esp8266CacheState *s)
{
    uint32_t size = (s->control & CACHE_MAP_2M) ? 2 * CACHE_1M : CACHE_1M;
    uint32_t offset = ((s->control & CACHE_SEGMENT) >> 16) * 2 * CACHE_1M;
    bool enabled = s->control & CACHE_ENABLE;

    if (!(s->control & CACHE_MAP_2M) && (s->control & CACHE_MAP_HIGH)) {
        offset += CACHE_1M;
    }
    /* Unknown chip-size wrapping is not simulated by erased-byte constants. */
    if (enabled && offset + size > s->image_size) {
        qemu_log_mask(LOG_GUEST_ERROR,
                      "esp8266.cache: selected bank is outside the image\n");
        enabled = false;
    }
    memory_region_transaction_begin();
    memory_region_set_enabled(&s->window, false);
    memory_region_set_alias_offset(&s->window, offset);
    memory_region_set_size(&s->window, size);
    memory_region_set_enabled(&s->window, enabled);
    memory_region_transaction_commit();
}

static uint64_t esp8266_cache_read(void *opaque, hwaddr address, unsigned size)
{
    Esp8266CacheState *s = opaque;

    return s->control;
}

static void esp8266_cache_write(void *opaque, hwaddr address,
                                uint64_t value, unsigned size)
{
    Esp8266CacheState *s = opaque;

    if (value & ~(CACHE_FIELDS | CACHE_FLUSH | CACHE_FLUSH_DONE)) {
        qemu_log_mask(LOG_UNIMP,
                      "esp8266.cache: unmodeled control bits 0x%08x\n",
                      (uint32_t)(value & ~(CACHE_FIELDS | CACHE_FLUSH |
                                           CACHE_FLUSH_DONE)));
    }
    /* Completion is readonly, including in a guest read/modify/write. */
    s->control = value & (CACHE_FIELDS | CACHE_FLUSH);
    esp8266_cache_update(s);
    /*
     * The supplied ROM requests a flush with bit0, polls bit1 and clears bit0.
     * This immutable read-through model has no resident cache lines or pending
     * fills. All flush work is therefore complete once the mapping is updated.
     */
    if (s->control & CACHE_FLUSH) {
        s->control |= CACHE_FLUSH_DONE;
    }
}

static const MemoryRegionOps esp8266_cache_ops = {
    .read = esp8266_cache_read,
    .write = esp8266_cache_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static void esp8266_cache_reset(DeviceState *dev)
{
    Esp8266CacheState *s = ESP8266_CACHE(dev);

    /* Disabled bootstrap state; not a verified silicon reset-value claim. */
    s->control = 0;
    esp8266_cache_update(s);
}

static void esp8266_cache_realize(DeviceState *dev, Error **errp)
{
    Esp8266CacheState *s = ESP8266_CACHE(dev);
    int64_t length;
    int ret;

    if (!s->blk) {
        return;
    }
    if (blk_supports_write_perm(s->blk)) {
        error_setg(errp,
                   "esp8266.cache: only readonly=on images are supported");
        return;
    }
    ret = blk_set_perm(s->blk, BLK_PERM_CONSISTENT_READ,
                       BLK_PERM_CONSISTENT_READ, errp);
    if (ret < 0) {
        return;
    }
    length = blk_getlength(s->blk);
    if (length < 0) {
        error_setg_errno(errp, -length, "esp8266.cache: cannot size image");
        return;
    }
    if (length < CACHE_1M || length > ESP8266_CACHE_MAX_FLASH ||
        !is_power_of_2(length)) {
        error_setg(errp, "esp8266.cache: image must be 1, 2, 4 or 8 MiB");
        return;
    }
    ret = blk_pread(s->blk, 0, length,
                   memory_region_get_ram_ptr(&s->storage), 0);
    if (ret < 0) {
        error_setg_errno(errp, -ret, "esp8266.cache: cannot read image");
        return;
    }
    s->image_size = length;
}

static void esp8266_cache_init(Object *obj)
{
    Esp8266CacheState *s = ESP8266_CACHE(obj);

    memory_region_init_io(&s->control_mmio, obj, &esp8266_cache_ops, s,
                          "esp8266.cache-control", 4);
    memory_region_init_rom(&s->storage, obj, "esp8266.flash-image",
                           ESP8266_CACHE_MAX_FLASH, &error_abort);
    memory_region_init_alias(&s->window, obj, "esp8266.cache-window",
                             &s->storage, 0, CACHE_1M);
    memory_region_set_enabled(&s->window, false);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->control_mmio);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->window);
}

static const Property esp8266_cache_properties[] = {
    DEFINE_PROP_DRIVE("drive", Esp8266CacheState, blk),
    DEFINE_PROP_END_OF_LIST(),
};

static const VMStateDescription esp8266_cache_vmstate = {
    .name = TYPE_ESP8266_CACHE,
    .unmigratable = true,
};

static void esp8266_cache_class_init(ObjectClass *klass, void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = esp8266_cache_realize;
    device_class_set_legacy_reset(dc, esp8266_cache_reset);
    device_class_set_props(dc, esp8266_cache_properties);
    dc->vmsd = &esp8266_cache_vmstate;
    dc->user_creatable = false;
}

static const TypeInfo esp8266_cache_type = {
    .name = TYPE_ESP8266_CACHE,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(Esp8266CacheState),
    .instance_init = esp8266_cache_init,
    .class_init = esp8266_cache_class_init,
};

static void esp8266_cache_register_types(void)
{
    type_register_static(&esp8266_cache_type);
}

type_init(esp8266_cache_register_types)

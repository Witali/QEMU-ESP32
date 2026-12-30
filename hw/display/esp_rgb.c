/*
 * ESP Display RGB emulation
 *
 * Copyright (c) 2023 Espressif Systems (Shanghai) Co. Ltd.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 or
 * (at your option) any later version.
 */

#include "qemu/osdep.h"
#include "qemu/module.h"
#include "qapi/error.h"
#include "sysemu/sysemu.h"
#include "hw/sysbus.h"
#include "hw/qdev-properties.h"
#include "hw/irq.h"
#include "hw/display/esp_rgb.h"
#include "ui/console.h"
#include "qemu/error-report.h"
#include "sysemu/dma.h"

#define RGB_WARNING 1
#define RGB_DEBUG   0

#define RGB_VERSION_MAJOR 0
#define RGB_VERSION_MINOR 2

static bool update_rgb_surface(ESPRgbState *s)
{
    DisplaySurface *surface;

    switch (s->bpp) {
    case BPP_32:
        surface = qemu_create_displaysurface_from(s->width, s->height,
                                                 PIXMAN_x8r8g8b8,
                                                 s->width * 4, NULL);
        break;
    case BPP_16:
        surface = qemu_create_displaysurface_from(s->width, s->height,
                                                 PIXMAN_r5g6b5,
                                                 QEMU_ALIGN_UP(s->width * 2, 4),
                                                 NULL);
        break;
    default:
        warn_report("[ESP RGB] Invalid %d bpp value", s->bpp);
        return false;
    }
    surface->flags = QEMU_ALLOCATED_FLAG;
    dpy_gfx_replace_surface(s->con, surface);
    return true;
}

static uint64_t esp_rgb_read(void *opaque, hwaddr addr, unsigned int size)
{
    ESPRgbState *s = ESP_RGB(opaque);
    uint32_t r = 0;

    /* Only accept 32-bit transactions */
    if (size != sizeof(uint32_t)) {
        return r;
    }

    switch(addr) {
        case A_RGB_VERSION:
            r = FIELD_DP32(r, RGB_VERSION, MAJOR, RGB_VERSION_MAJOR);
            r = FIELD_DP32(r, RGB_VERSION, MINOR, RGB_VERSION_MINOR);
            break;

        case A_RGB_WIN_SIZE:
            r = FIELD_DP32(r, RGB_WIN_SIZE, WIDTH, s->width);
            r = FIELD_DP32(r, RGB_WIN_SIZE, HEIGHT, s->height);
            break;

        case A_RGB_UPDATE_FROM:
            r = FIELD_DP32(r, RGB_UPDATE_FROM, X, s->from_x);
            r = FIELD_DP32(r, RGB_UPDATE_FROM, Y, s->from_y);
            break;

        case A_RGB_UPDATE_TO:
            r = FIELD_DP32(r, RGB_UPDATE_TO, X, s->to_x);
            r = FIELD_DP32(r, RGB_UPDATE_TO, Y, s->to_y);
            break;

        case A_RGB_UPDATE_CONTENT:
            r = s->color_content;
            break;

        case A_RGB_UPDATE_STATUS:
            r = s->update_area;
            break;

        case A_RGB_BPP_VALUE:
            r = s->bpp;
            break;

        default:
#if RGB_WARNING
            warn_report("[ESP RGB] Unsupported read to 0x%lx", (unsigned long) addr);
#endif
            break;
    }

#if RGB_DEBUG
    info_report("[ESP RGB] Reading 0x%lx (0x%x)", addr, r);
#endif

    return r;
}


static void esp_rgb_write(void *opaque, hwaddr addr,
                       uint64_t value, unsigned int size)
{
    ESPRgbState *s = ESP_RGB(opaque);
    uint32_t width = 0;
    uint32_t height = 0;

    /* Only accept 32-bit transactions */
    if (size != sizeof(uint32_t)) {
        return;
    }

#if RGB_DEBUG
    info_report("[ESP RGB] Writing 0x%lx = %08lx", addr, value);
#endif

    switch(addr) {
        case A_RGB_WIN_SIZE:
            width = FIELD_EX32(value, RGB_WIN_SIZE, WIDTH);
            height = FIELD_EX32(value, RGB_WIN_SIZE, HEIGHT);

            /* Check the bounds of the new window size */
            s->width = MIN(width, ESP_RGB_MAX_WIDTH);
            s->height = MIN(height, ESP_RGB_MAX_HEIGHT);
            /* Make sure it's bigger than 10x10 */
            s->width = MAX(s->width, 10);
            s->height = MAX(s->height, 10);

            /* Update the window size */
            s->do_update_surface = true;
            break;

        case A_RGB_UPDATE_STATUS:
            s->update_area = FIELD_EX32(value, RGB_UPDATE_STATUS, ENA) != 0;
            break;

        case A_RGB_UPDATE_FROM:
            s->from_x = FIELD_EX32(value, RGB_UPDATE_FROM, X);
            s->from_y = FIELD_EX32(value, RGB_UPDATE_FROM, Y);
            break;

        case A_RGB_UPDATE_TO:
            s->to_x = FIELD_EX32(value, RGB_UPDATE_TO, X);
            s->to_y = FIELD_EX32(value, RGB_UPDATE_TO, Y);
            break;

        case A_RGB_UPDATE_CONTENT:
            s->color_content = (uint32_t) value;
            break;

        case A_RGB_BPP_VALUE:
            if (value != BPP_16 && value != BPP_32) {
                warn_report("[ESP RGB] Invalid %" PRIu64 " bpp value", value);
                break;
            }
            s->bpp = (BppEnum) value;
            s->do_update_surface = true;
            break;

        default:
#if RGB_WARNING
            warn_report("[ESP RGB] Unsupported write to 0x%lx (%08lx)", (unsigned long) addr, (unsigned long) value);
#endif
            break;
    }

}


static void rgb_update(void *opaque)
{
    ESPRgbState *s = opaque;
    DisplaySurface *surface;
    uint32_t width, height;
    size_t bytes_per_pixel, row_bytes, total_bytes;
    int stride;
    hwaddr src = s->color_content;
    AddressSpace *src_as = NULL;
    const uint8_t *vram_data = NULL;

    if (!s->con) {
        return;
    }
    if (s->do_update_surface) {
        if (!update_rgb_surface(s)) {
            s->update_area = false;
            return;
        }
        s->do_update_surface = false;
    }

    if (!s->update_area) {
        return;
    }
    /* Every request, including a rejected one, consumes the update flag. */
    s->update_area = false;
    surface = qemu_console_surface(s->con);

    /* Check endpoints before subtracting or doing any source/DMA access. */
    if (s->from_x >= s->to_x || s->from_y >= s->to_y ||
        s->to_x > surface_width(surface) ||
        s->to_y > surface_height(surface)) {
#if RGB_WARNING
        warn_report("[ESP RGB] Invalid drawing area");
#endif
        return;
    }

    width = s->to_x - s->from_x;
    height = s->to_y - s->from_y;
    bytes_per_pixel = surface_bytes_per_pixel(surface);
    stride = surface_stride(surface);
    if ((bytes_per_pixel != 2 && bytes_per_pixel != 4) || stride <= 0) {
        return;
    }
    /* Surface dimensions are bounded by ESP_RGB_MAX_WIDTH/HEIGHT. */
    row_bytes = width * bytes_per_pixel;
    total_bytes = row_bytes * height;

    /* VRAM is guest-mapped; use its RAM backing, not a second mapping. */
    if (src <= memory_region_size(&s->vram) &&
        total_bytes <= memory_region_size(&s->vram) - src) {
        vram_data = (uint8_t *) memory_region_get_ram_ptr(&s->vram) + src;
    } else if (address_space_access_valid(&s->intram_as, src, total_bytes,
                                          false, MEMTXATTRS_UNSPECIFIED)) {
        src_as = &s->intram_as;
    } else {
#if RGB_WARNING
        warn_report("[ESP RGB] Invalid color content address or length");
#endif
        return;
    }

    for (uint32_t i = 0; i < height; i++) {
        uint8_t *dest = (uint8_t *) surface_data(surface) +
            (s->from_y + i) * (size_t) stride + s->from_x * bytes_per_pixel;

        if (vram_data) {
            memcpy(dest, vram_data, row_bytes);
            vram_data += row_bytes;
        } else {
            dma_memory_read(src_as, src, dest, row_bytes,
                            MEMTXATTRS_UNSPECIFIED);
            src += row_bytes;
        }
    }

    dpy_gfx_update(s->con, s->from_x, s->from_y, width, height);
}


static void rgb_invalidate(void *opaque)
{
    ESPRgbState* s = (ESPRgbState*) opaque;

    if (s->con) {
        DisplaySurface *surface = qemu_console_surface(s->con);

        /* A resize may still be pending; clear only the current allocation. */
        memset(surface_data(surface), 0,
               (size_t) surface_stride(surface) * surface_height(surface));
    }
}


static const GraphicHwOps fb_ops = {
    .invalidate = rgb_invalidate,
    .gfx_update  = rgb_update
};


static void esp_rgb_realize(DeviceState *dev, Error **errp)
{
    ESPRgbState* s = ESP_RGB(dev);

    if (!s->intram) {
        error_setg(errp, "ESP RGB requires internal RAM");
        return;
    }
    /* Create an address space for internal RAM so that we can read data from it on GUI update */
    address_space_init(&s->intram_as, s->intram, "esp.rgb.intram_as");

    if (s->console_enabled) {
        s->con = graphic_console_init(DEVICE(s), 0, &fb_ops, s);
        if (!update_rgb_surface(s)) {
            error_setg(errp, "Invalid ESP RGB surface format");
            return;
        }
        rgb_invalidate(s);
    }
}


static const MemoryRegionOps esp_rgb_ops = {
    .read =  esp_rgb_read,
    .write = esp_rgb_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
};


static void esp_rgb_init(Object *obj)
{
    ESPRgbState* s = ESP_RGB(obj);
    SysBusDevice *sbd = SYS_BUS_DEVICE(obj);

    memory_region_init_io(&s->iomem, obj, &esp_rgb_ops, s,
                          TYPE_ESP_RGB, ESP_RGB_IO_SIZE);
    sysbus_init_mmio(sbd, &s->iomem);

    /* Default window size */
    s->width = ESP_RGB_MAX_WIDTH;
    s->height = ESP_RGB_MAX_HEIGHT;
    s->update_area = false;
    s->bpp = DEFAULT_BPP;

    /* Create a memory region that can be used as a framebuffer by the guest */
    memory_region_init_ram(&s->vram, OBJECT(s), "esp-rgb-vram", ESP_RGB_MAX_VRAM_SIZE, &error_abort);

    /* Create an AddressSpace out of the MemoryRegion to be able to perform DMA */
    address_space_init(&s->vram_as, &s->vram, "esp.rgb.vram_as");
}


static void esp_rgb_reset_hold(Object *obj, ResetType type)
{
    ESPRgbState* s = ESP_RGB(obj);

    /* Default window size */
    s->width = ESP_RGB_MAX_WIDTH;
    s->height = ESP_RGB_MAX_HEIGHT;
    s->update_area = false;
    s->do_update_surface = true;
    s->from_x = 0;
    s->from_y = 0;
    s->to_x = 0;
    s->to_y = 0;
}


static void esp_rgb_class_init(ObjectClass *klass, void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);
    ResettableClass *rc = RESETTABLE_CLASS(klass);
    static const Property properties[] = {
        DEFINE_PROP_BOOL("console-enabled", ESPRgbState,
                         console_enabled, true),
        DEFINE_PROP_END_OF_LIST(),
    };

    rc->phases.hold = esp_rgb_reset_hold;
    dc->realize = esp_rgb_realize;
    device_class_set_props(dc, properties);
}

static const TypeInfo esp_rgb_info = {
    .name = TYPE_ESP_RGB,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(ESPRgbState),
    .instance_init = esp_rgb_init,
    .class_init = esp_rgb_class_init,
};

static void esp_rgb_register_types(void)
{
    type_register_static(&esp_rgb_info);
}

type_init(esp_rgb_register_types)

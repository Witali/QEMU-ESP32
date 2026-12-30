/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Production RGB callbacks with checked host writes and real pixman strides. */
#include "qemu/osdep.h"
#include "qemu/module.h"
#include "hw/sysbus.h"
#include "hw/display/esp_rgb.h"
#include "ui/console.h"
#include "sysemu/dma.h"
#include "qemu/error-report.h"

static ESPRgbState *active;
static DisplaySurface *current;
static uint8_t vram[4096], intram[4096];
static unsigned checks, writes, updates, allocations, dma_reads, source_checks;
static unsigned warnings;

#define CHECK(condition) do { \
    checks++; \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

static size_t capacity(void)
{
    return (size_t) surface_stride(current) * surface_height(current);
}

/* Fail before any out-of-range host write, including on a regression. */
static void check_destination(void *dest, size_t length)
{
    uintptr_t base = (uintptr_t) surface_data(current);
    uintptr_t address = (uintptr_t) dest;

    CHECK(address >= base && address - base <= capacity());
    CHECK(length <= capacity() - (address - base));
    writes++;
}

static void *checked_copy(void *dest, const void *src, size_t length)
{
    check_destination(dest, length);
    return memcpy(dest, src, length);
}

static void *checked_clear(void *dest, int value, size_t length)
{
    check_destination(dest, length);
    return memset(dest, value, length);
}

DisplaySurface *qemu_console_surface(QemuConsole *con)
{
    CHECK(con == active->con);
    return current;
}

DisplaySurface *qemu_create_displaysurface_from(int width, int height,
                                               pixman_format_code_t format,
                                               int stride, uint8_t *data)
{
    DisplaySurface *surface = calloc(1, sizeof(*surface));

    CHECK(surface != NULL && data == NULL && stride % 4 == 0);
    surface->image = pixman_image_create_bits(format, width, height, NULL,
                                              stride);
    CHECK(surface->image != NULL);
    CHECK(surface_stride(surface) == stride);
    memset(surface_data(surface), 0xa5, (size_t) stride * height);
    allocations++;
    return surface;
}

void dpy_gfx_replace_surface(QemuConsole *con, DisplaySurface *surface)
{
    CHECK(con == active->con);
    if (current) {
        pixman_image_unref(current->image);
        free(current);
    }
    current = surface;
}

void dpy_gfx_update(QemuConsole *con, int x, int y, int width, int height)
{
    CHECK(con == active->con && x >= 0 && y >= 0);
    CHECK(width > 0 && height > 0);
    CHECK(x + width <= surface_width(current));
    CHECK(y + height <= surface_height(current));
    updates++;
}

uint64_t memory_region_size(MemoryRegion *region)
{
    CHECK(region == &active->vram);
    return sizeof(vram);
}

void *memory_region_get_ram_ptr(MemoryRegion *region)
{
    CHECK(region == &active->vram);
    source_checks++;
    return vram;
}

bool address_space_access_valid(AddressSpace *as, hwaddr address, hwaddr length,
                                bool is_write, MemTxAttrs attrs)
{
    CHECK(as == &active->intram_as && !is_write);
    source_checks++;
    return address >= 0x10000 && length <= sizeof(intram) &&
           address - 0x10000 <= sizeof(intram) - length;
}

MemTxResult address_space_rw(AddressSpace *as, hwaddr address,
                             MemTxAttrs attrs, void *buffer, hwaddr length,
                             bool is_write)
{
    bool valid = address_space_access_valid(as, address, length, false, attrs);

    CHECK(valid && !is_write);
    checked_copy(buffer, intram + address - 0x10000, length);
    dma_reads++;
    return MEMTX_OK;
}

static void checked_warning(const char *format, ...)
{
    warnings++;
}

/* Exercise the actual static register/callback functions, without registering
 * or running a machine. Unused QOM setup is discarded by the standalone link.
 * Host copy/clear shims reject bad ranges before touching memory. */
#undef ESP_RGB
#define ESP_RGB(obj) ((ESPRgbState *)(obj))
#undef type_init
#define type_init(fn)
#define memcpy checked_copy
#define memset checked_clear
#define warn_report checked_warning
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "../../hw/display/esp_rgb.c"
#pragma GCC diagnostic pop
#undef warn_report
#undef memset
#undef memcpy
#undef type_init

static void prepare(ESPRgbState *s, BppEnum bpp, uint32_t width, uint32_t height)
{
    bool created;

    memset(s, 0, sizeof(*s));
    active = s;
    s->con = (QemuConsole *) s;
    s->width = width;
    s->height = height;
    s->bpp = bpp;
    created = update_rgb_surface(s);
    CHECK(created);
    for (size_t i = 0; i < sizeof(vram); i++) {
        vram[i] = i * 17 + 3;
        intram[i] = i * 23 + 7;
    }
    writes = updates = dma_reads = source_checks = 0;
}

static void test_draw(BppEnum bpp, uint32_t width, bool dma)
{
    ESPRgbState s;
    size_t pixel_bytes = bpp / 8, consumed = 0;
    const uint8_t *source = dma ? intram : vram;

    prepare(&s, bpp, width, 10);
    s.from_x = 1;
    s.from_y = 2;
    s.to_x = width;
    s.to_y = 10;
    s.color_content = dma ? 0x10000 : 0;
    s.update_area = true;
    rgb_update(&s);
    CHECK(!s.update_area && updates == 1 && writes == 8);
    CHECK(dma_reads == (dma ? 8 : 0));
    for (int y = 0; y < surface_height(current); y++) {
        const uint8_t *row = (uint8_t *) surface_data(current) +
                             y * surface_stride(current);
        for (int byte = 0; byte < surface_stride(current); byte++) {
            bool drawn = y >= 2 && byte >= pixel_bytes &&
                         byte < width * pixel_bytes;
            CHECK(row[byte] == (drawn ? source[consumed++] : 0xa5));
        }
    }
    CHECK(consumed == (width - 1) * 8 * pixel_bytes);
}

static void test_rejected_requests(BppEnum bpp)
{
    ESPRgbState s;
    const uint64_t invalid_formats[] = { 0, 15, 24, UINT32_MAX, UINT64_MAX };
    const uint32_t invalid_rectangles[][4] = {
        { 1, 1, 1, 2 }, { 2, 1, 1, 2 }, { 1, 2, 2, 1 },
        { 0, 0, 12, 10 }, { 0, 0, 11, 11 },
        { UINT16_MAX, UINT16_MAX, 1, 1 },
    };

    prepare(&s, bpp, 11, 10);
    for (size_t i = 0; i < G_N_ELEMENTS(invalid_formats); i++) {
        esp_rgb_write(&s, A_RGB_BPP_VALUE, invalid_formats[i], 4);
        CHECK(s.bpp == bpp && !s.do_update_surface);
    }
    CHECK(writes == 0 && source_checks == 0);
    for (size_t i = 0; i < G_N_ELEMENTS(invalid_rectangles); i++) {
        s.from_x = invalid_rectangles[i][0];
        s.from_y = invalid_rectangles[i][1];
        s.to_x = invalid_rectangles[i][2];
        s.to_y = invalid_rectangles[i][3];
        s.update_area = true;
        rgb_update(&s);
        CHECK(!s.update_area && writes == 0 && source_checks == 0);
    }
    s.from_x = s.from_y = 0;
    s.to_x = s.to_y = 1;
    s.color_content = UINT32_MAX;
    s.update_area = true;
    rgb_update(&s);
    CHECK(!s.update_area && writes == 0 && updates == 0);
}

static void test_last_pixel(BppEnum bpp, bool dma)
{
    ESPRgbState s;
    size_t pixel_bytes = bpp / 8;
    const uint8_t *source = dma ? intram : vram;
    const uint8_t *data;

    prepare(&s, bpp, ESP_RGB_MAX_WIDTH, ESP_RGB_MAX_HEIGHT);
    s.from_x = s.width - 1;
    s.from_y = s.height - 1;
    s.to_x = s.width;
    s.to_y = s.height;
    s.color_content = (dma ? 0x10000 : 0) + sizeof(vram) - pixel_bytes;
    s.update_area = true;
    rgb_update(&s);
    CHECK(!s.update_area && writes == 1 && updates == 1);
    data = surface_data(current);
    CHECK(data[capacity() - pixel_bytes - 1] == 0xa5);
    CHECK(memcmp(data + capacity() - pixel_bytes,
                 source + sizeof(vram) - pixel_bytes, pixel_bytes) == 0);
}

static void check_cleared(void)
{
    const uint8_t *data = surface_data(current);

    for (size_t i = 0; i < capacity(); i++) {
        CHECK(data[i] == 0);
    }
}

static void test_resize_reset(BppEnum bpp)
{
    ESPRgbState s;
    unsigned before;

    prepare(&s, bpp, 11, 10);
    /* Clear a supported format, including row padding. */
    rgb_invalidate(&s);
    check_cleared();
    before = allocations;
    esp_rgb_write(&s, A_RGB_WIN_SIZE, (17 << 16) | 13, 4);
    CHECK(s.width == 17 && s.height == 13 && s.do_update_surface);
    rgb_invalidate(&s);
    CHECK(allocations == before && surface_width(current) == 11);
    rgb_update(&s);
    CHECK(allocations == before + 1 && !s.do_update_surface);
    CHECK(surface_width(current) == 17 && surface_height(current) == 13);
    CHECK(surface_bits_per_pixel(current) == bpp);
    /* Reset keeps the existing format/content register semantics. */
    s.color_content = 37;
    s.update_area = true;
    esp_rgb_reset_hold((Object *) &s, RESET_TYPE_COLD);
    CHECK(s.width == ESP_RGB_MAX_WIDTH && s.height == ESP_RGB_MAX_HEIGHT);
    CHECK(s.bpp == bpp && s.color_content == 37 && !s.update_area);
    CHECK(s.from_x == 0 && s.from_y == 0 && s.to_x == 0 && s.to_y == 0);
    CHECK(s.do_update_surface);
    rgb_invalidate(&s);
    check_cleared();
    rgb_update(&s);
    CHECK(surface_width(current) == ESP_RGB_MAX_WIDTH);
    CHECK(surface_height(current) == ESP_RGB_MAX_HEIGHT);
    CHECK(surface_bits_per_pixel(current) == bpp && !s.do_update_surface);
}

static void test_register_contract(void)
{
    ESPRgbState s;
    unsigned before;

    prepare(&s, DEFAULT_BPP, ESP_RGB_MAX_WIDTH, ESP_RGB_MAX_HEIGHT);
    before = allocations;
    esp_rgb_write(&s, A_RGB_BPP_VALUE, BPP_16, 4);
    CHECK(s.bpp == BPP_16 && s.do_update_surface);
    rgb_update(&s);
    CHECK(surface_bits_per_pixel(current) == 16 && allocations == before + 1);
    esp_rgb_write(&s, A_RGB_BPP_VALUE, BPP_32, 4);
    rgb_update(&s);
    CHECK(surface_bits_per_pixel(current) == 32 && allocations == before + 2);
    esp_rgb_write(&s, A_RGB_WIN_SIZE, 0, 4);
    CHECK(s.width == 10 && s.height == 10);
    esp_rgb_write(&s, A_RGB_WIN_SIZE, UINT32_MAX, 4);
    CHECK(s.width == ESP_RGB_MAX_WIDTH && s.height == ESP_RGB_MAX_HEIGHT);
    esp_rgb_write(&s, A_RGB_BPP_VALUE, BPP_16, 1);
    CHECK(s.bpp == BPP_32);
    s.con = NULL;
    s.update_area = true;
    rgb_update(&s);
    rgb_invalidate(&s);
    CHECK(s.update_area && allocations == before + 2);
}

int main(void)
{
    for (size_t i = 0; i < 2; i++) {
        BppEnum bpp = i ? BPP_32 : BPP_16;

        test_draw(bpp, 10, false);
        test_draw(bpp, 11, false);
        test_draw(bpp, 11, true);
        test_last_pixel(bpp, false);
        test_last_pixel(bpp, true);
        test_rejected_requests(bpp);
        test_resize_reset(bpp);
    }
    test_register_contract();
    pixman_image_unref(current->image);
    free(current);
    printf("PASS ESP RGB: %u always-on checks, %u rejected inputs\n",
           checks, warnings);
    return 0;
}

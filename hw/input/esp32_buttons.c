/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Momentary switches on a separate CYD console. The expander owns the latch. */
#include "qemu/osdep.h"
#include "hw/irq.h"
#include "hw/qdev-properties.h"
#include "hw/sysbus.h"
#include "qapi/error.h"
#include "qemu/module.h"
#include "sysemu/runstate.h"
#include "ui/console.h"
#include "ui/input.h"
#include "ui/vgafont.h"

#define TYPE_ESP32_BUTTONS "esp32-buttons"
OBJECT_DECLARE_SIMPLE_TYPE(ESP32Buttons, ESP32_BUTTONS)

#define WIDTH 768
#define HEIGHT 300
enum {
    BLUE = 0x2873ad, RED = 0xce4848, GREEN = 0x32846b,
    VIOLET = 0x6e6687, INK = 0x26364a,
};

typedef struct Button {
    int x, y, radius;
    uint32_t color;
    const char *label;
    const char *hint;
} Button;

/* Adapt the PowerManga buttons-layout.svg front view. Index is the PCF pin. */
static const Button buttons[] = {
    { 118,  87, 34, BLUE,   "UP",          "W" },
    { 118, 221, 34, BLUE,   "DOWN",        "S" },
    {  51, 154, 34, BLUE,   "LEFT",        "A" },
    { 185, 154, 34, BLUE,   "RIGHT",       "D" },
    { 681, 206, 58, RED,    "FIRE",        "SPACE / RET" },
    { 587, 128, 43, GREEN,  "UPGRADE",     "U" },
    { 304,  40, 23, VIOLET, "PAUSE",       "P" },
    { 464,  40, 23, VIOLET, "MENU / BACK", "ESC" },
};

/* Each switch has three independent key bits. Zero means unbound. */
typedef struct ButtonKey {
    uint8_t pin;
    uint8_t source;
} ButtonKey;

static const ButtonKey keymap[Q_KEY_CODE__MAX] = {
    [Q_KEY_CODE_UP]    = { 0, 1 }, [Q_KEY_CODE_W]   = { 0, 2 },
    [Q_KEY_CODE_DOWN]  = { 1, 1 }, [Q_KEY_CODE_S]   = { 1, 2 },
    [Q_KEY_CODE_LEFT]  = { 2, 1 }, [Q_KEY_CODE_A]   = { 2, 2 },
    [Q_KEY_CODE_RIGHT] = { 3, 1 }, [Q_KEY_CODE_D]   = { 3, 2 },
    [Q_KEY_CODE_SPC]   = { 4, 1 }, [Q_KEY_CODE_RET] = { 4, 2 },
    [Q_KEY_CODE_KP_ENTER] = { 4, 4 },
    [Q_KEY_CODE_U]     = { 5, 1 },
    [Q_KEY_CODE_P]     = { 6, 1 },
    [Q_KEY_CODE_ESC]   = { 7, 1 },
};

static const uint8_t mouse_bits[INPUT_BUTTON__MAX] = {
    [INPUT_BUTTON_LEFT]   = 1u << 3,
    [INPUT_BUTTON_MIDDLE] = 1u << 4,
    [INPUT_BUTTON_RIGHT]  = 1u << 5,
};

struct ESP32Buttons {
    SysBusDevice parent_obj;
    QemuConsole *con;
    QemuInputHandlerState *keyboard;
    QemuInputHandlerState *pointer;
    VMChangeStateEntry *vmstate;
    qemu_irq pins[ARRAY_SIZE(buttons)];
    uint8_t sources[ARRAY_SIZE(buttons)];
    uint8_t mouse[INPUT_BUTTON__MAX]; /* Captured pin + 1, zero if free. */
    int x, y;
    uint8_t pressed;
    uint8_t drawn;
    bool hold;
    bool pcf8575;
    bool full_redraw;
};

static void buttons_set(ESP32Buttons *s, unsigned pin, uint8_t bit, bool down)
{
    uint8_t old = s->sources[pin];
    uint8_t next = down ? old | bit : old & ~bit;

    if (old == next) {
        return;
    }
    s->sources[pin] = next;
    /* Only the first press and last release change the electrical level. */
    if (!old || !next) {
        s->pressed ^= 1u << pin;
        qemu_set_irq(s->pins[pin], !next);
    }
}

static void buttons_release(ESP32Buttons *s)
{
    memset(s->mouse, 0, sizeof(s->mouse));
    for (int i = 0; i < ARRAY_SIZE(buttons); i++) {
        buttons_set(s, i, UINT8_MAX, false);
    }
}

static void buttons_hold(void *opaque, int line, int level)
{
    ESP32Buttons *s = opaque;

    s->hold = level;
    s->full_redraw = true;
    buttons_release(s);
}

static void buttons_runstate(void *opaque, bool running, RunState state)
{
    /* Key-up events are discarded while the VM is stopped. */
    if (!running) {
        buttons_release(opaque);
    }
}

static void buttons_key(DeviceState *dev, QemuConsole *src, InputEvent *event)
{
    ESP32Buttons *s = ESP32_BUTTONS(dev);
    InputKeyEvent *key = event->u.key.data;
    unsigned code = qemu_input_key_value_to_qcode(key->key);

    if (!s->hold && code < ARRAY_SIZE(keymap) && keymap[code].source) {
        buttons_set(s, keymap[code].pin, keymap[code].source, key->down);
    }
}

static bool inside(const Button *b, int x, int y)
{
    int64_t dx = x - b->x;
    int64_t dy = y - b->y;

    return dx * dx + dy * dy <= b->radius * b->radius;
}

static void buttons_pointer(DeviceState *dev, QemuConsole *src,
                            InputEvent *event)
{
    ESP32Buttons *s = ESP32_BUTTONS(dev);

    if (event->type == INPUT_EVENT_KIND_ABS) {
        InputMoveEvent *m = event->u.abs.data;

        if (m->axis == INPUT_AXIS_X) {
            s->x = qemu_input_scale_axis(m->value, INPUT_EVENT_ABS_MIN,
                                         INPUT_EVENT_ABS_MAX, 0, WIDTH - 1);
        } else if (m->axis == INPUT_AXIS_Y) {
            s->y = qemu_input_scale_axis(m->value, INPUT_EVENT_ABS_MIN,
                                         INPUT_EVENT_ABS_MAX, 0, HEIGHT - 1);
        }
    } else {
        InputBtnEvent *click = event->u.btn.data;
        unsigned id = click->button;

        if (s->hold || id >= ARRAY_SIZE(mouse_bits) || !mouse_bits[id]) {
            return;
        }
        /* Capture until release, even if the pointer moves off the button. */
        if (!click->down && s->mouse[id]) {
            buttons_set(s, s->mouse[id] - 1, mouse_bits[id], false);
            s->mouse[id] = 0;
        } else if (click->down && !s->mouse[id]) {
            for (int i = 0; i < ARRAY_SIZE(buttons); i++) {
                if (inside(&buttons[i], s->x, s->y)) {
                    s->mouse[id] = i + 1;
                    buttons_set(s, i, mouse_bits[id], true);
                    break;
                }
            }
        }
    }
}

static const QemuInputHandler keyboard_handler = {
    .name = "CYD button keys",
    .mask = INPUT_EVENT_MASK_KEY,
    .event = buttons_key,
};

static const QemuInputHandler pointer_handler = {
    .name = "CYD button pointer",
    .mask = INPUT_EVENT_MASK_ABS | INPUT_EVENT_MASK_BTN,
    .event = buttons_pointer,
};

/* qemu_console_resize() allocates an x8r8g8b8 surface. */
static void fill(DisplaySurface *ds, int x, int y, int w, int h, uint32_t color)
{
    int stride = surface_stride(ds);
    uint8_t *data = surface_data(ds);

    for (int row = y; row < y + h; row++) {
        uint32_t *pixels = (uint32_t *)(data + row * stride);

        for (int col = x; col < x + w; col++) {
            pixels[col] = color;
        }
    }
}

static void label(DisplaySurface *ds, int cx, int y, const char *text,
                  int scale, uint32_t color)
{
    int x = cx - 4 * scale * (int)strlen(text);

    for (; *text; text++, x += 8 * scale) {
        const uint8_t *glyph = &vgafont16[16 * (uint8_t)*text];

        for (int row = 0; row < 16; row++) {
            for (int col = 0; col < 8; col++) {
                if (glyph[row] & (0x80 >> col)) {
                    fill(ds, x + col * scale, y + row * scale,
                         scale, scale, color);
                }
            }
        }
    }
}

static void draw_button(DisplaySurface *ds, int pin, bool on)
{
    const Button *b = &buttons[pin];
    int r = b->radius;
    int shift = on ? 2 : 0;
    uint32_t text = on ? INK : 0xffffff;
    int stride = surface_stride(ds);
    uint8_t *data = surface_data(ds);

    for (int y = b->y - r; y <= b->y + r; y++) {
        uint32_t *pixels = (uint32_t *)(data + y * stride);

        for (int x = b->x - r; x <= b->x + r; x++) {
            int dx = x - b->x, dy = y - b->y + (on ? 0 : 2);
            uint32_t color = on ? 0xffdf8a : b->color;

            if (!inside(b, x, y)) {
                continue;
            }
            if (dx * dx + dy * dy > (r - 4) * (r - 4)) {
                color = on ? b->color : INK;
            }
            pixels[x] = color;
        }
    }
    if (pin >= 6) {
        label(ds, b->x, b->y - 9 + shift, b->hint, 1, text);
        label(ds, b->x, b->y + r + 5, b->label, 1, INK);
    } else {
        int scale = pin == 4 ? 2 : 1;

        label(ds, b->x, b->y - 16 * scale + shift, b->label, scale, text);
        label(ds, b->x, b->y + 1 + shift, b->hint, 1, text);
    }
}

static void buttons_draw(void *opaque)
{
    ESP32Buttons *s = opaque;
    uint8_t changed = s->drawn ^ s->pressed;
    DisplaySurface *ds;
    /* The pin indicators and level readout share the central panel. */
    int x1 = 240, y1 = 175, x2 = 528, y2 = 237;
    char levels[24];

    if (!s->full_redraw && !changed) {
        return;
    }
    ds = qemu_console_surface(s->con);
    if (s->full_redraw) {
        fill(ds, 0, 0, WIDTH, HEIGHT, 0xe0e7ee);
        fill(ds, 240, 100, 288, 152, INK);
        label(ds, WIDTH / 2, 111, s->pcf8575 ? "PCF8575" : "PCF8574",
              2, 0xffffff);
        label(ds, WIDTH / 2, 144, "I2C0  /  ACTIVE LOW", 1, 0xb9cee1);
    } else {
        fill(ds, 240, 221, 288, 16, INK);
    }
    snprintf(levels, sizeof(levels), "SWITCH LEVELS   0x%02X",
             0xffu ^ s->pressed);
    label(ds, WIDTH / 2, 221, s->hold ? "BOOT HOLD" : levels, 1,
          s->hold ? 0xffdf8a : 0xffffff);
    for (int i = 0; i < ARRAY_SIZE(buttons); i++) {
        const Button *b = &buttons[i];
        bool on = s->pressed & (1u << i);
        char pin[4];
        int x = 272 + 32 * i;

        if (!s->full_redraw && !(changed & (1u << i))) {
            continue;
        }
        draw_button(ds, i, on);
        fill(ds, x - 13, 175, 26, 30, on ? 0xffdf8a : 0x101f32);
        snprintf(pin, sizeof(pin), s->pcf8575 ? "P0%d" : "P%d", i);
        label(ds, x, 182, pin, 1, on ? INK : 0xb9cee1);
        x1 = MIN(x1, b->x - b->radius);
        y1 = MIN(y1, b->y - b->radius);
        x2 = MAX(x2, b->x + b->radius + 1);
        y2 = MAX(y2, b->y + b->radius + 1);
    }
    s->drawn = s->pressed;
    /* SDL presents once per update. Combine all damage into one rectangle. */
    if (s->full_redraw) {
        s->full_redraw = false;
        dpy_gfx_update_full(s->con);
    } else {
        dpy_gfx_update(s->con, x1, y1, x2 - x1, y2 - y1);
    }
}

static int buttons_flags(void *opaque)
{
    return GRAPHIC_FLAGS_HOST_CONTROLS;
}

static void buttons_invalidate(void *opaque)
{
    ESP32Buttons *s = opaque;

    s->full_redraw = true;
}

static const GraphicHwOps buttons_ops = {
    .get_flags = buttons_flags,
    .invalidate = buttons_invalidate,
    .gfx_update = buttons_draw,
};

static void buttons_reset(DeviceState *dev)
{
    ESP32Buttons *s = ESP32_BUTTONS(dev);

    buttons_release(s);
    s->x = s->y = 0;
    s->full_redraw = true;
}

static void buttons_realize(DeviceState *dev, Error **errp)
{
    ESP32Buttons *s = ESP32_BUTTONS(dev);
    Error *err = NULL;

    qdev_init_gpio_out(dev, s->pins, ARRAY_SIZE(s->pins));
    qdev_init_gpio_in_named(dev, buttons_hold, "hold", 1);
    s->con = graphic_console_init(dev, 0, &buttons_ops, s);
    qemu_console_resize(s->con, WIDTH, HEIGHT);
    s->full_redraw = true;
    s->pointer = qemu_input_handler_register(dev, &pointer_handler);
    qemu_input_handler_bind(s->pointer, dev->id, 0, &err);
    if (err) {
        qemu_input_handler_unregister(s->pointer);
        graphic_console_close(s->con);
        error_propagate(errp, err);
        return;
    }
    s->keyboard = qemu_input_handler_register(dev, &keyboard_handler);
    s->vmstate = qdev_add_vm_change_state_handler(dev, buttons_runstate, s);
}

static void buttons_unrealize(DeviceState *dev)
{
    ESP32Buttons *s = ESP32_BUTTONS(dev);

    buttons_release(s);
    qemu_del_vm_change_state_handler(s->vmstate);
    qemu_input_handler_unregister(s->keyboard);
    qemu_input_handler_unregister(s->pointer);
    graphic_console_close(s->con);
}

static Property buttons_properties[] = {
    DEFINE_PROP_BOOL("pcf8575", ESP32Buttons, pcf8575, false),
    DEFINE_PROP_END_OF_LIST(),
};

static void buttons_class_init(ObjectClass *klass, void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->user_creatable = false;
    dc->realize = buttons_realize;
    dc->unrealize = buttons_unrealize;
    device_class_set_props(dc, buttons_properties);
    device_class_set_legacy_reset(dc, buttons_reset);
}

static const TypeInfo buttons_types[] = {
    {
        .name = TYPE_ESP32_BUTTONS,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(ESP32Buttons),
        .class_init = buttons_class_init,
    },
};

DEFINE_TYPES(buttons_types)

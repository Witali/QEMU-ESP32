/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Momentary switches on a separate CYD console. The expander owns the latch. */
#include "qemu/osdep.h"
#include "hw/irq.h"
#include "hw/sysbus.h"
#include "qapi/error.h"
#include "qemu/module.h"
#include "sysemu/runstate.h"
#include "ui/console.h"
#include "ui/input.h"
#include "ui/vgafont.h"

#define TYPE_ESP32_BUTTONS "esp32-buttons"
OBJECT_DECLARE_SIMPLE_TYPE(ESP32Buttons, ESP32_BUTTONS)

#define WIDTH 600
#define HEIGHT 276
#define KEY_HEIGHT 64

typedef struct Button {
    int x, y, w;
    const char *label;
    const char *hint;
    QKeyCode keys[3];
} Button;

/* Array index is the PCF8574 pin. Keep hit boxes and captions together. */
static const Button buttons[] = {
    { 112,  52,  88, "UP",      "P0  W",   { Q_KEY_CODE_UP, Q_KEY_CODE_W } },
    { 112, 196,  88, "DOWN",    "P1  S",   { Q_KEY_CODE_DOWN, Q_KEY_CODE_S } },
    {  16, 124,  88, "LEFT",    "P2  A",   { Q_KEY_CODE_LEFT, Q_KEY_CODE_A } },
    { 208, 124,  88, "RIGHT",   "P3  D",   { Q_KEY_CODE_RIGHT, Q_KEY_CODE_D } },
    { 320,  88, 128, "FIRE",    "P4  SPACE/RET",
      { Q_KEY_CODE_SPC, Q_KEY_CODE_RET, Q_KEY_CODE_KP_ENTER } },
    { 456,  88, 128, "UPGRADE", "P5  U",   { Q_KEY_CODE_U } },
    { 320, 160, 128, "PAUSE",   "P6  P",   { Q_KEY_CODE_P } },
    { 456, 160, 128, "MENU",    "P7  ESC", { Q_KEY_CODE_ESC } },
};

struct ESP32Buttons {
    SysBusDevice parent_obj;
    QemuConsole *con;
    QemuInputHandlerState *keyboard;
    QemuInputHandlerState *pointer;
    VMChangeStateEntry *vmstate;
    qemu_irq pins[ARRAY_SIZE(buttons)];
    bool down[Q_KEY_CODE__MAX];
    uint8_t mouse[INPUT_BUTTON__MAX];
    int x, y;
    uint8_t pressed;
    bool hold;
    bool dirty;
};

static void buttons_update(ESP32Buttons *s)
{
    uint8_t pressed = 0;

    for (int i = 0; i < ARRAY_SIZE(s->mouse); i++) {
        pressed |= s->mouse[i];
    }
    for (int i = 0; i < ARRAY_SIZE(buttons); i++) {
        const Button *b = &buttons[i];

        for (int j = 0; j < ARRAY_SIZE(b->keys); j++) {
            if (b->keys[j] && s->down[b->keys[j]]) {
                pressed |= 1u << i;
            }
        }
        if ((s->pressed ^ pressed) & (1u << i)) {
            qemu_set_irq(s->pins[i], !(pressed & (1u << i)));
        }
    }
    s->dirty |= s->pressed != pressed;
    s->pressed = pressed;
}

static void buttons_release(ESP32Buttons *s)
{
    memset(s->down, 0, sizeof(s->down));
    memset(s->mouse, 0, sizeof(s->mouse));
    buttons_update(s);
}

static void buttons_hold(void *opaque, int line, int level)
{
    ESP32Buttons *s = opaque;

    s->hold = level;
    s->dirty = true;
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

    if (!s->hold && code < ARRAY_SIZE(s->down)) {
        s->down[code] = key->down;
        buttons_update(s);
    }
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
        InputButton id = click->button;

        if (s->hold || (id != INPUT_BUTTON_LEFT && id != INPUT_BUTTON_RIGHT &&
                        id != INPUT_BUTTON_MIDDLE)) {
            return;
        }
        /* Capture until release, even if the pointer moves off the button. */
        if (!click->down) {
            s->mouse[id] = 0;
        } else if (!s->mouse[id]) {
            for (int i = 0; i < ARRAY_SIZE(buttons); i++) {
                const Button *b = &buttons[i];

                if (s->x >= b->x && s->x < b->x + b->w &&
                    s->y >= b->y && s->y < b->y + KEY_HEIGHT) {
                    s->mouse[id] = 1u << i;
                    break;
                }
            }
        }
        buttons_update(s);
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
    for (int row = y; row < y + h; row++) {
        uint32_t *pixels = (uint32_t *)((uint8_t *)surface_data(ds) +
                                       row * surface_stride(ds));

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

static void buttons_draw(void *opaque)
{
    ESP32Buttons *s = opaque;
    DisplaySurface *ds = qemu_console_surface(s->con);

    if (!s->dirty) {
        return;
    }
    fill(ds, 0, 0, WIDTH, HEIGHT, 0x101923);
    label(ds, 72, 9, "PCF8574", 2, 0xf2f7fa);
    label(ds, 215, 16, "I2C0 / ACTIVE LOW", 1, 0x91a8bf);
    label(ds, 530, 16, s->hold ? "BOOT HOLD" : "P0 - P7", 1,
          s->hold ? 0xffb464 : 0x91a8bf);
    for (int i = 0; i < ARRAY_SIZE(buttons); i++) {
        const Button *b = &buttons[i];
        bool on = s->pressed & (1u << i);
        int cx = b->x + b->w / 2;
        uint32_t accent = i < 4 ? 0x69daf2 : 0xffc071;

        fill(ds, 320 + i * 18, 18, 12, 10, on ? accent : 0x344454);
        fill(ds, b->x, b->y, b->w, KEY_HEIGHT, on ? accent : 0x27394a);
        fill(ds, b->x, b->y + KEY_HEIGHT - 3, b->w, 3,
             on ? 0xf2f7fa : 0x42576b);
        label(ds, cx, b->y + 7, b->label, 2, on ? 0x101923 : 0xf2f7fa);
        label(ds, cx, b->y + 39, b->hint, 1, on ? 0x101923 : accent);
    }
    s->dirty = false;
    dpy_gfx_update_full(s->con);
}

static int buttons_flags(void *opaque)
{
    return GRAPHIC_FLAGS_HOST_CONTROLS;
}

static void buttons_invalidate(void *opaque)
{
    ESP32Buttons *s = opaque;

    s->dirty = true;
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
    s->dirty = true;
}

static void buttons_realize(DeviceState *dev, Error **errp)
{
    ESP32Buttons *s = ESP32_BUTTONS(dev);
    Error *err = NULL;

    qdev_init_gpio_out(dev, s->pins, ARRAY_SIZE(s->pins));
    qdev_init_gpio_in_named(dev, buttons_hold, "hold", 1);
    s->con = graphic_console_init(dev, 0, &buttons_ops, s);
    qemu_console_resize(s->con, WIDTH, HEIGHT);
    s->dirty = true;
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

static void buttons_class_init(ObjectClass *klass, void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->user_creatable = false;
    dc->realize = buttons_realize;
    dc->unrealize = buttons_unrealize;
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

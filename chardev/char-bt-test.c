/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Opt-in fixture backend. It never opens a socket, radio or keyboard device. */
#include "qemu/osdep.h"
#include "chardev/char.h"
#include "chardev/bt-test.h"
#include "qapi/error.h"
#include "qemu/module.h"
#include "migration/blocker.h"
#include "sysemu/replay.h"
#include "sysemu/reset.h"

#define TYPE_CHARDEV_BT_TEST "chardev-bt-test"
OBJECT_DECLARE_SIMPLE_TYPE(BtTestChardev, CHARDEV_BT_TEST)

struct BtTestChardev {
    Chardev parent;
    BtTest model;
    Error *migration_blocker;
    bool registered, flushing;
};

static void bt_chr_flush(Chardev *chr)
{
    BtTestChardev *s = CHARDEV_BT_TEST(chr);
    uint8_t data[256];
    unsigned budget = 0;

    if (s->flushing) {
        return;
    }
    s->flushing = true;
    /* Bounded even for the smallest Host Buffer Size (one-byte fragments). */
    while (budget < 32768) {
        int capacity = qemu_chr_be_can_write(chr);
        size_t length;

        if (capacity <= 0) {
            break;
        }
        length = bt_test_read(&s->model, data, MIN(capacity, sizeof(data)));
        if (!length) {
            break;
        }
        qemu_chr_be_write(chr, data, length);
        budget += length;
    }
    s->flushing = false;
}

static int bt_chr_write(Chardev *chr, const uint8_t *data, int length)
{
    BtTestChardev *s = CHARDEV_BT_TEST(chr);

    bt_test_feed(&s->model, data, length);
    bt_chr_flush(chr);
    return length;
}

static void bt_chr_reset(void *opaque)
{
    BtTestChardev *s = opaque;

    bt_test_reset(&s->model);
}

static void bt_chr_reset_set(Object *obj, bool value, Error **errp)
{
    if (!value) {
        error_setg(errp, "Write true to reset this synthetic transport");
        return;
    }
    bt_chr_reset(CHARDEV_BT_TEST(obj));
}

static void bt_chr_disconnect_set(Object *obj, bool value, Error **errp)
{
    BtTestChardev *s = CHARDEV_BT_TEST(obj);

    if (!value || !bt_test_disconnect(&s->model)) {
        error_setg(errp, "Synthetic disconnect requires a live fixture link");
        return;
    }
    bt_chr_flush(CHARDEV(obj));
}

static char *bt_chr_scenario_get(Object *obj, Error **errp)
{
    return g_strdup(bt_test_scenario_name(CHARDEV_BT_TEST(obj)->model.scenario));
}

static void bt_chr_scenario_set(Object *obj, const char *value, Error **errp)
{
    BtTestChardev *s = CHARDEV_BT_TEST(obj);

    for (unsigned i = 0; i < BT_TEST_SCENARIOS; i++) {
        if (!strcmp(value, bt_test_scenario_name(i))) {
            if (!bt_test_set_scenario(&s->model, i)) {
                error_setg(errp, "Reset and drain the synthetic transport before changing scenario");
            }
            return;
        }
    }
    error_setg(errp, "Unknown synthetic association scenario");
}

static int hex_digit(char c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

static void bt_chr_keys_set(Object *obj, const char *value, Error **errp)
{
    uint8_t keys[7];
    BtTestChardev *s = CHARDEV_BT_TEST(obj);

    if (strlen(value) != 20) {
        error_setg(errp, "Use seven hexadecimal bytes: modifier and six HID usages");
        return;
    }
    for (unsigned i = 0; i < 7; i++) {
        int high = hex_digit(value[3 * i]);
        int low = hex_digit(value[3 * i + 1]);

        if (high < 0 || low < 0 || (i < 6 && value[3 * i + 2] != ' ')) {
            error_setg(errp, "Invalid synthetic HID usage-state encoding");
            return;
        }
        keys[i] = (high << 4) | low;
    }
    if (!bt_test_keys(&s->model, keys[0], keys + 1)) {
        error_setg(errp, "Synthetic report rejected: require Boot channels, queue space and valid usages");
        return;
    }
    bt_chr_flush(CHARDEV(obj));
}

static char *bt_chr_status_get(Object *obj, Error **errp)
{
    BtTest *s = &CHARDEV_BT_TEST(obj)->model;

    /* No addresses, reports, passkeys, session material or environment values. */
    return g_strdup_printf(
        "synthetic-v1 scenario=%s resets=%" PRIu64
        " commands=%" PRIu64 " acl=%" PRIu64 " reports=%" PRIu64
        " errors=%" PRIu64 " linked=%u authenticated=%u encrypted=%u boot=%u"
        " fault=%u event_queue=%u acl_queue=%u host_pending=%u",
        bt_test_scenario_name(s->scenario), s->resets, s->commands,
        s->acl_packets, s->reports, s->errors, s->linked, s->authenticated,
        s->encrypted, s->boot, s->fault, s->events.count, s->acl.count,
        s->host_pending);
}

static void bt_chr_open(Chardev *chr, ChardevBackend *backend,
                        bool *be_opened, Error **errp)
{
    BtTestChardev *s = CHARDEV_BT_TEST(chr);
    ChardevCommon *common = backend ? backend->u.null.data : NULL;

    if ((common && common->logfile) || replay_mode != REPLAY_MODE_NONE) {
        error_setg(errp, "Synthetic Bluetooth test backend does not support logging or replay");
        return;
    }
    error_setg(&s->migration_blocker,
               "Synthetic Bluetooth test session cannot be migrated or snapshotted");
    if (migrate_add_blocker(&s->migration_blocker, errp) < 0) {
        return;
    }
    qemu_register_reset(bt_chr_reset, s);
    s->registered = true;
    *be_opened = true;
}

static void bt_chr_init(Object *obj)
{
    bt_test_init(&CHARDEV_BT_TEST(obj)->model);
}

static void bt_chr_finalize(Object *obj)
{
    BtTestChardev *s = CHARDEV_BT_TEST(obj);

    if (s->registered) {
        qemu_unregister_reset(bt_chr_reset, s);
    }
    migrate_del_blocker(&s->migration_blocker);
    memset(&s->model, 0, sizeof(s->model));
}

static void bt_chr_class_init(ObjectClass *oc, void *data)
{
    ChardevClass *cc = CHARDEV_CLASS(oc);

    cc->open = bt_chr_open;
    cc->chr_write = bt_chr_write;
    cc->chr_accept_input = bt_chr_flush;
    object_class_property_add_str(oc, "x-synthetic-scenario",
                                  bt_chr_scenario_get, bt_chr_scenario_set);
    object_class_property_add_str(oc, "x-synthetic-keys", NULL, bt_chr_keys_set);
    object_class_property_add_str(oc, "x-synthetic-status", bt_chr_status_get, NULL);
    object_class_property_add_bool(oc, "x-synthetic-reset", NULL, bt_chr_reset_set);
    object_class_property_add_bool(oc, "x-synthetic-disconnect", NULL,
                                   bt_chr_disconnect_set);
}

static const TypeInfo bt_chr_type = {
    .name = TYPE_CHARDEV_BT_TEST,
    .parent = TYPE_CHARDEV,
    .instance_size = sizeof(BtTestChardev),
    .instance_init = bt_chr_init,
    .instance_finalize = bt_chr_finalize,
    .class_init = bt_chr_class_init,
};

static void bt_chr_register(void)
{
    type_register_static(&bt_chr_type);
}

type_init(bt_chr_register);

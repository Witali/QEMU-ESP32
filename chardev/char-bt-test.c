/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Opt-in fixture backend. It never opens a socket, radio or keyboard device. */
#include "qemu/osdep.h"
#include "chardev/char.h"
#include "chardev/bt-test.h"
#include "crypto/random.h"
#include "qapi/error.h"
#include "qemu/module.h"
#include "qemu/option.h"
#include "qemu/cutils.h"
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

static char *bt_chr_profile_get(Object *obj, Error **errp)
{
    return g_strdup(bt_test_profile_info(CHARDEV_BT_TEST(obj)->model.profile)->name);
}

static void bt_chr_profile_set(Object *obj, const char *value, Error **errp)
{
    BtTestChardev *s = CHARDEV_BT_TEST(obj);

    for (unsigned i = 0; i < BT_TEST_PROFILES; i++) {
        if (!strcmp(value, bt_test_profile_info(i)->name)) {
            if (!bt_test_set_profile(&s->model, i)) {
                error_setg(errp, "Reset and drain the fixture before changing profile");
            }
            return;
        }
    }
    error_setg(errp, "Unknown synthetic device profile");
}

static char *bt_chr_capabilities_get(Object *obj, Error **errp)
{
    return g_strdup(bt_test_profile_info(
        CHARDEV_BT_TEST(obj)->model.profile)->capabilities);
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
        if (s->model.profile == BT_TEST_BLE_KEYBOARD ||
            s->model.profile == BT_TEST_BLE_CONTROLS) {
            error_setg(errp, "Synthetic HIDS report rejected: require encrypted fixture, selected CCCD, active protocol, queue space and valid usages");
            return;
        }
        error_setg(errp, "Synthetic report rejected: require Boot channels, queue space and valid usages");
        return;
    }
    bt_chr_flush(CHARDEV(obj));
}

static bool bt_chr_hex(const char *value, uint8_t *data,
                       unsigned maximum, unsigned *length)
{
    size_t chars = strlen(value);
    unsigned n = chars ? (chars + 1) / 3 : 0;

    if (n > maximum || (chars && chars != 3u * n - 1u)) {
        return false;
    }
    for (unsigned i = 0; i < n; i++) {
        int high = hex_digit(value[3 * i]);
        int low = hex_digit(value[3 * i + 1]);
        if (high < 0 || low < 0 || (i + 1 < n && value[3 * i + 2] != ' ')) {
            return false;
        }
        data[i] = (high << 4) | low;
    }
    *length = n;
    return true;
}

static void bt_chr_consumer_set(Object *obj, const char *value, Error **errp)
{
    BtTestChardev *s = CHARDEV_BT_TEST(obj);
    uint8_t data[2];
    unsigned n;

    if (!bt_chr_hex(value, data, 2, &n) || n != 2 ||
        !bt_test_consumer(&s->model, data[0] | ((unsigned)data[1] << 8))) {
        error_setg(errp, "Synthetic Consumer report rejected: require two little-endian bytes, selector0..03ff and subscribed secure HID-controls fixture");
        return;
    }
    bt_chr_flush(CHARDEV(obj));
}

static void bt_chr_system_set(Object *obj, const char *value, Error **errp)
{
    BtTestChardev *s = CHARDEV_BT_TEST(obj);
    uint8_t data[1];
    unsigned n;

    if (!bt_chr_hex(value, data, 1, &n) || n != 1 ||
        !bt_test_system(&s->model, data[0])) {
        error_setg(errp, "Synthetic System report rejected: require one mask byte0..07 and subscribed secure HID-controls fixture");
        return;
    }
    bt_chr_flush(CHARDEV(obj));
}

static void bt_chr_mouse_set(Object *obj, const char *value, Error **errp)
{
    BtTestChardev *s = CHARDEV_BT_TEST(obj);
    uint8_t data[3];
    unsigned n;

    if (!bt_chr_hex(value, data, 3, &n) || n != 3 ||
        !bt_test_mouse(&s->model, data[0],
                       data[1] < 128 ? data[1] : (int)data[1] - 256,
                       data[2] < 128 ? data[2] : (int)data[2] - 256)) {
        error_setg(errp, "Synthetic mouse rejected: use buttons0..7 and signed X/Y -127..127 with Boot channels and queue space");
        return;
    }
    bt_chr_flush(CHARDEV(obj));
}

static void bt_chr_sensor_set(Object *obj, const char *value, Error **errp)
{
    BtTestChardev *s = CHARDEV_BT_TEST(obj);
    const char *end;
    int battery, temperature;

    if (qemu_strtoi(value, &end, 10, &battery) || battery < 0 || *end != ' ' ||
        qemu_strtoi(end + 1, &end, 10, &temperature) || *end ||
        !bt_test_sensor(&s->model, battery, temperature)) {
        error_setg(errp, "Synthetic sensor rejected: use battery percent and temperature in0.01C, with sensor profile and queue space");
        return;
    }
    bt_chr_flush(CHARDEV(obj));
}

static void bt_chr_data_set(Object *obj, const char *value, Error **errp)
{
    BtTestChardev *s = CHARDEV_BT_TEST(obj);
    uint8_t data[BT_TEST_DATA_MAX];
    unsigned n;

    if (!bt_chr_hex(value, data, sizeof(data), &n) ||
        !bt_test_data(&s->model, data, n)) {
        error_setg(errp, "Synthetic data rejected: use at most20 hexadecimal bytes, with data profile and queue space");
        return;
    }
    bt_chr_flush(CHARDEV(obj));
}

static char *bt_chr_status_get(Object *obj, Error **errp)
{
    BtTest *s = &CHARDEV_BT_TEST(obj)->model;

    /* No addresses, reports, passkeys, session material or environment values. */
    return g_strdup_printf(
        "%s scenario=%s resets=%" PRIu64
        " commands=%" PRIu64 " acl=%" PRIu64 " reports=%" PRIu64
        " errors=%" PRIu64 " linked=%u authenticated=%u encrypted=%u boot=%u"
        " fault=%u event_queue=%u acl_queue=%u host_pending=%u",
        s->profile == BT_TEST_KEYBOARD ? "synthetic-v1" :
        s->profile == BT_TEST_BLE_CONTROLS ? "synthetic-v4" :
        s->profile == BT_TEST_BLE_KEYBOARD ? "synthetic-v3" : "synthetic-v2",
        bt_test_scenario_name(s->scenario), s->resets, s->commands,
        s->acl_packets, s->reports, s->errors, s->linked, s->authenticated,
        s->encrypted, s->boot, s->fault, s->events.count, s->acl.count,
        s->host_pending);
}

static void bt_chr_open(Chardev *chr, ChardevBackend *backend,
                        bool *be_opened, Error **errp)
{
    BtTestChardev *s = CHARDEV_BT_TEST(chr);
    ChardevBtTest *opts = backend ? backend->u.bt_test.data : NULL;
    ChardevCommon *common = opts ? qapi_ChardevBtTest_base(opts) : NULL;

    if ((common && common->logfile) || replay_mode != REPLAY_MODE_NONE) {
        error_setg(errp, "Synthetic Bluetooth test backend does not support logging or replay");
        return;
    }
    if (opts && opts->profile) {
        Error *local_err = NULL;
        bt_chr_profile_set(OBJECT(chr), opts->profile, &local_err);
        if (local_err) {
            error_propagate(errp, local_err);
            return;
        }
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

static void bt_chr_parse(QemuOpts *opts, ChardevBackend *backend, Error **errp)
{
    ChardevBtTest *fixture = g_new0(ChardevBtTest, 1);

    backend->type = CHARDEV_BACKEND_KIND_BT_TEST;
    backend->u.bt_test.data = fixture;
    qemu_chr_parse_common(opts, qapi_ChardevBtTest_base(fixture));
    fixture->profile = g_strdup(qemu_opt_get(opts, "profile"));
}

static bool bt_chr_entropy(void *opaque, uint8_t bytes[8])
{
    Error *error = NULL;
    int result;

    (void)opaque;
    result = qcrypto_random_bytes(bytes, 8, &error);
    error_free(error);
    return result == 0;
}

static void bt_chr_init(Object *obj)
{
    BtTest *model = &CHARDEV_BT_TEST(obj)->model;

    bt_test_init(model);
    bt_test_bind_entropy(model, bt_chr_entropy, NULL);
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
    cc->parse = bt_chr_parse;
    cc->chr_write = bt_chr_write;
    cc->chr_accept_input = bt_chr_flush;
    object_class_property_add_str(oc, "x-synthetic-scenario",
                                  bt_chr_scenario_get, bt_chr_scenario_set);
    object_class_property_add_str(oc, "x-synthetic-keys", NULL, bt_chr_keys_set);
    object_class_property_add_str(oc, "x-synthetic-consumer", NULL, bt_chr_consumer_set);
    object_class_property_add_str(oc, "x-synthetic-system", NULL, bt_chr_system_set);
    object_class_property_add_str(oc, "x-synthetic-profile",
                                  bt_chr_profile_get, bt_chr_profile_set);
    object_class_property_add_str(oc, "x-synthetic-capabilities",
                                  bt_chr_capabilities_get, NULL);
    object_class_property_add_str(oc, "x-synthetic-mouse", NULL, bt_chr_mouse_set);
    object_class_property_add_str(oc, "x-synthetic-sensor", NULL, bt_chr_sensor_set);
    object_class_property_add_str(oc, "x-synthetic-data", NULL, bt_chr_data_set);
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

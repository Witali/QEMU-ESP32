/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Startup address validation with the real I2C core and PCF models. */
#include "qemu/osdep.h"
#include "hw/i2c/i2c.h"
#include "hw/i2c/i2c_mux_pca954x.h"
#include "hw/qdev-properties.h"
#include "qapi/error.h"
#include "qemu/module.h"
#include "qemu/rcu.h"

#define CHECK(condition) do { \
    if (!(condition)) { \
        g_error("%s:%d: %s", __FILE__, __LINE__, #condition); \
    } \
} while (0)

#define TYPE_ADDRESS_PARENT "test-i2c-address-parent"
#define TYPE_ADDRESS_PCF "test-i2c-address-pcf"
#define TYPE_ADDRESS_GLOBAL "test-i2c-address-global"
#define TYPE_ADDRESS_LEGACY "test-i2c-address-legacy"

static unsigned finalized;
static unsigned general_calls;

static void counted_finalize(Object *obj)
{
    finalized++;
}

static int legacy_event(I2CSlave *dev, enum i2c_event event)
{
    if (event == I2C_START_SEND) {
        general_calls++;
    }
    return 0;
}

static void legacy_class_init(ObjectClass *klass, void *data)
{
    I2C_SLAVE_CLASS(klass)->event = legacy_event;
}

static const TypeInfo test_types[] = {
    { .name = TYPE_ADDRESS_PARENT, .parent = TYPE_DEVICE },
    { .name = TYPE_ADDRESS_PCF, .parent = "pcf8575",
      .instance_finalize = counted_finalize },
    { .name = TYPE_ADDRESS_GLOBAL, .parent = "pcf8575" },
    { .name = TYPE_ADDRESS_LEGACY, .parent = TYPE_I2C_SLAVE,
      .class_init = legacy_class_init },
};

static DeviceState *new_parent(void)
{
    DeviceState *dev = qdev_new(TYPE_ADDRESS_PARENT);

    CHECK(qdev_realize(dev, NULL, &error_abort));
    return dev;
}

static void free_parent(DeviceState *dev)
{
    object_unparent(OBJECT(dev));
    object_unref(OBJECT(dev));
    drain_call_rcu();
}

static void set(I2CSlave *dev, const char *name, const char *value)
{
    CHECK(object_property_parse(OBJECT(dev), name, value, &error_abort));
}

static void realize(I2CSlave *dev, I2CBus *bus, uint8_t expected)
{
    CHECK(qdev_realize(DEVICE(dev), BUS(bus), &error_abort));
    CHECK(object_property_get_uint(OBJECT(dev), "address", &error_abort) ==
          expected);
    object_unref(OBJECT(dev));
}

static void reject(I2CSlave *dev, I2CBus *bus, const char *reason)
{
    Error *err = NULL;
    int children = BUS(bus)->num_children;

    CHECK(!qdev_realize(DEVICE(dev), BUS(bus), &err));
    CHECK(err && strstr(error_get_pretty(err), reason));
    CHECK(!DEVICE(dev)->realized && !qdev_get_parent_bus(DEVICE(dev)));
    CHECK(BUS(bus)->num_children == children);
    error_free(err);
    object_unref(OBJECT(dev));
}

static void test_straps(void)
{
    static const struct {
        const char *model;
        const char *variant;
        uint8_t base;
    } cases[] = {
        { "pcf8574", "pcf8574", 0x20 },
        { "pcf8574", "pcf8574a", 0x38 },
        { "pcf8575", NULL, 0x20 },
    };

    for (unsigned c = 0; c < G_N_ELEMENTS(cases); c++) {
        DeviceState *parent = new_parent();
        I2CBus *bus = i2c_init_bus(parent, "straps");

        for (unsigned bits = 0; bits < 8; bits++) {
            I2CSlave *dev = I2C_SLAVE(qdev_new(cases[c].model));

            if (cases[c].variant) {
                set(dev, "variant", cases[c].variant);
            }
            set(dev, "a0", bits & 1 ? "on" : "off");
            set(dev, "a1", bits & 2 ? "on" : "off");
            set(dev, "a2", bits & 4 ? "on" : "off");
            realize(dev, bus, cases[c].base | bits);
        }
        CHECK(BUS(bus)->num_children == 8);
        free_parent(parent);
    }
}

static void test_defaults_and_ranges(void)
{
    DeviceState *parent = new_parent();
    I2CBus *a = i2c_init_bus(parent, "first");
    I2CBus *b = i2c_init_bus(parent, "second");
    I2CSlave *dev;
    Error *err = NULL;

    realize(I2C_SLAVE(qdev_new("pcf8574")), a, 0x20);
    realize(I2C_SLAVE(qdev_new("pcf8575")), b, 0x20);
    realize(i2c_slave_new("pcf8574", 0x3f), a, 0x3f);
    dev = i2c_slave_new("pcf8575", 0x23);
    set(dev, "a0", "on");
    CHECK(qdev_realize(DEVICE(dev), BUS(a), &error_abort));
    CHECK(!object_property_set_uint(OBJECT(dev), "address", 0x24, &err));
    CHECK(err && strstr(error_get_pretty(err), "after it was realized"));
    CHECK(dev->address == 0x23);
    error_free(err);
    object_unref(OBJECT(dev));
    for (unsigned address = 0; address < 256; address++) {
        if (address < 0x20 || address > 0x27) {
            reject(i2c_slave_new("pcf8575", address), a,
                   "outside the permitted");
        }
        if (!((address >= 0x20 && address <= 0x27) ||
              (address >= 0x38 && address <= 0x3f))) {
            reject(i2c_slave_new("pcf8574", address), a,
                   "outside the permitted");
        }
    }
    dev = i2c_slave_new("pcf8575", 0x21);
    set(dev, "a0", "off");
    reject(dev, a, "conflicts with address");
    dev = i2c_slave_new("pcf8574", 0x3a);
    set(dev, "variant", "pcf8574");
    reject(dev, a, "outside the permitted");
    free_parent(parent);
}

static void test_collision_cleanup(void)
{
    DeviceState *parent = new_parent();
    I2CBus *bus = i2c_init_bus(parent, "collision");
    I2CSlave *dev;
    unsigned before = finalized;

    realize(i2c_slave_new("pcf8574", 0x20), bus, 0x20);
    reject(i2c_slave_new(TYPE_ADDRESS_PCF, 0x20), bus,
           "already used");
    CHECK(finalized == before + 1);
    reject(i2c_slave_new(TYPE_ADDRESS_PCF, 0), bus,
           "outside the permitted");
    CHECK(finalized == before + 2);
    realize(i2c_slave_new(TYPE_ADDRESS_PCF, 0x21), bus, 0x21);
    reject(i2c_slave_new("pcf8574", 0x21), bus, "already used");
    dev = I2C_SLAVE(QTAILQ_FIRST(&BUS(bus)->children)->child);
    CHECK(qdev_set_parent_bus(DEVICE(dev), BUS(bus), &error_abort));
    CHECK(BUS(bus)->num_children == 2);
    free_parent(parent);
    CHECK(finalized == before + 3);
}

static void test_reprepare_and_reparent(void)
{
    DeviceState *parent = new_parent();
    I2CBus *first = i2c_init_bus(parent, "original");
    I2CBus *second = i2c_init_bus(parent, "destination");
    I2CBus *third = i2c_init_bus(parent, "available");
    I2CSlave *dev = I2C_SLAVE(qdev_new("pcf8575"));
    Error *err = NULL;

    CHECK(!dev->address_explicit);
    set(dev, "a0", "on");
    CHECK(i2c_slave_prepare_address(dev, &error_abort));
    CHECK(dev->address == 0x21 && !dev->address_explicit);
    set(dev, "a0", "off");
    set(dev, "a1", "on");
    CHECK(i2c_slave_prepare_address(dev, &error_abort));
    CHECK(dev->address == 0x22 && !dev->address_explicit);
    CHECK(qdev_realize(DEVICE(dev), BUS(first), &error_abort));
    device_cold_reset(DEVICE(dev));
    CHECK(i2c_start_send(first, 0x22) == 0);
    CHECK(i2c_send(first, 0x12) == 0);
    CHECK(i2c_send(first, 0x34) == 0);
    i2c_end_transfer(first);
    realize(i2c_slave_new("pcf8574", 0x22), second, 0x22);
    CHECK(!qdev_set_parent_bus(DEVICE(dev), BUS(second), &err));
    CHECK(err && strstr(error_get_pretty(err), "already used"));
    error_free(err);
    CHECK(qdev_get_parent_bus(DEVICE(dev)) == BUS(first));
    CHECK(BUS(first)->num_children == 1 && BUS(second)->num_children == 1);
    CHECK(dev->address == 0x22 && DEVICE(dev)->realized);
    CHECK(i2c_slave_prepare_address(dev, &error_abort));
    CHECK(i2c_start_recv(first, 0x22) == 0);
    CHECK(i2c_recv(first) == 0x12);
    CHECK(i2c_recv(first) == 0x34);
    i2c_end_transfer(first);
    CHECK(qdev_set_parent_bus(DEVICE(dev), BUS(third), &error_abort));
    CHECK(qdev_get_parent_bus(DEVICE(dev)) == BUS(third));
    CHECK(BUS(first)->num_children == 0 && BUS(third)->num_children == 1);
    CHECK(i2c_start_recv(third, 0x22) == 0);
    CHECK(i2c_recv(third) == 0x12);
    CHECK(i2c_recv(third) == 0x34);
    i2c_end_transfer(third);
    object_unref(OBJECT(dev));
    free_parent(parent);
}

static void test_legacy_and_mux(void)
{
    DeviceState *parent = new_parent();
    I2CBus *bus = i2c_init_bus(parent, "legacy");
    I2CSlave *mux;

    realize(i2c_slave_new(TYPE_ADDRESS_LEGACY, 0), bus, 0);
    realize(i2c_slave_new(TYPE_ADDRESS_LEGACY, 0), bus, 0);
    realize(i2c_slave_new(TYPE_ADDRESS_LEGACY, 255), bus, 255);
    realize(i2c_slave_new(TYPE_ADDRESS_LEGACY, 255), bus, 255);
    general_calls = 0;
    CHECK(i2c_start_send(bus, 0) == 0);
    CHECK(general_calls == 4);
    i2c_end_transfer(bus);
    mux = i2c_slave_new(TYPE_PCA9546, 0x70);
    CHECK(qdev_realize(DEVICE(mux), BUS(bus), &error_abort));
    realize(i2c_slave_new("pcf8575", 0x20),
            pca954x_i2c_get_bus(mux, 0), 0x20);
    realize(i2c_slave_new("pcf8575", 0x20),
            pca954x_i2c_get_bus(mux, 1), 0x20);
    /* Enable only one branch: the real mux matcher forwards its read. */
    CHECK(i2c_start_send(bus, 0x70) == 0);
    CHECK(i2c_send(bus, 1) == 0);
    i2c_end_transfer(bus);
    device_cold_reset(DEVICE(mux));
    CHECK(i2c_start_recv(bus, 0x20) != 0);
    i2c_end_transfer(bus);
    CHECK(i2c_start_send(bus, 0x70) == 0);
    CHECK(i2c_send(bus, 1) == 0);
    i2c_end_transfer(bus);
    CHECK(i2c_start_recv(bus, 0x20) == 0);
    CHECK(i2c_recv(bus) == 0xff);
    i2c_end_transfer(bus);
    object_unref(OBJECT(mux));
    free_parent(parent);
}

static void test_global_address(void)
{
    static GlobalProperty global = {
        .driver = TYPE_ADDRESS_GLOBAL, .property = "address", .value = "0x22",
    };
    DeviceState *parent = new_parent();
    I2CBus *bus = i2c_init_bus(parent, "global");

    qdev_prop_register_global(&global);
    realize(I2C_SLAVE(qdev_new(TYPE_ADDRESS_GLOBAL)), bus, 0x22);
    realize(i2c_slave_new(TYPE_ADDRESS_GLOBAL, 0x23), bus, 0x23);
    CHECK(global.used);
    free_parent(parent);
}

int main(int argc, char **argv)
{
    g_test_init(&argc, &argv, NULL);
    module_call_init(MODULE_INIT_QOM);
    type_register_static_array(test_types, G_N_ELEMENTS(test_types));
    g_test_add_func("/i2c/address/straps", test_straps);
    g_test_add_func("/i2c/address/defaults-ranges", test_defaults_and_ranges);
    g_test_add_func("/i2c/address/collision-cleanup", test_collision_cleanup);
    g_test_add_func("/i2c/address/reprepare-reparent",
                    test_reprepare_and_reparent);
    g_test_add_func("/i2c/address/legacy-mux", test_legacy_and_mux);
    g_test_add_func("/i2c/address/global", test_global_address);
    return g_test_run();
}

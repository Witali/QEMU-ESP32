/*
 * QTest verifying that every ESP machine initializes cleanly under
 * -accel qtest and advances virtual time with qtest_clock_step().
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 or
 * (at your option) any later version.
 */

#include "qemu/osdep.h"
#include "qemu/timer.h"
#include "esp-qtest.h"

static void test_machine_init(const void *data)
{
    const char *machine = data;
    QTestState *qts;
    g_autofree char *bios = NULL;
    g_autofree char *quoted_bios = NULL;
    int ret;

    if (g_str_equal(machine, "esp32c2")) {
        /* This CPU-stopped initialization case needs no vendor firmware.
         * Match the C2 loader's required ROM size with synthetic zero bytes. */
        int fd = g_file_open_tmp("qtest-c2-rom-XXXXXX", &bios, NULL);
        g_assert_cmpint(fd, >=, 0);
        ret = ftruncate(fd, 0x90000);
        g_assert_cmpint(ret, ==, 0);
        ret = close(fd);
        g_assert_cmpint(ret, ==, 0);
        quoted_bios = esp_qtest_quote_path(bios);
        qts = qtest_initf("-machine %s -bios %s", machine, quoted_bios);
    } else {
        qts = qtest_initf("-machine %s", machine);
    }

    int64_t now = qtest_clock_step(qts, 10 * SCALE_MS);
    g_assert_cmpint(now, ==, 10 * SCALE_MS);
    esp_qtest_quit(qts);
    if (bios) {
        ret = unlink(bios);
        g_assert_cmpint(ret, ==, 0);
    }
}

static void add_esp_machine_test(const char *mname)
{
    g_autofree char *path =
        g_strdup_printf("/esp/machine/%s/qtest-init", mname);
    qtest_add_data_func_full(path, g_strdup(mname), test_machine_init, g_free);
}

static void register_machine_tests(void)
{
    esp_qtest_for_every_machine(add_esp_machine_test);
}

ESP_QTEST_SUITE(register_machine_tests)

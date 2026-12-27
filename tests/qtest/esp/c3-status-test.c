/*
 * C3 raw peripheral source status is independent of CPU interrupt masking.
 * ESP32-C3 TRM v1.4, chapter 8, interrupt matrix status registers.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "qemu/osdep.h"
#include "esp-qtest.h"

#define C3_INTMATRIX 0x600c2000

static void test_c3_raw_status(void)
{
    QTestState *qts = qtest_init("-machine esp32c3");
    const unsigned sources[] = { 0, 31, 32, 61 };
    uint32_t expected[2] = { 0 };

    for (size_t i = 0; i < ARRAY_SIZE(sources); ++i) {
        unsigned source = sources[i];
        qtest_set_irq_in(qts, "/machine/intmatrix", NULL, source, 1);
        expected[source / 32] |= UINT32_C(1) << (source % 32);
    }
    /* The CPU enables and map entries are still at reset values. */
    for (unsigned word = 0; word < 2; ++word) {
        uint32_t value = qtest_readl(qts, C3_INTMATRIX + 0xf8 + word * 4);
        g_assert_cmphex(value, ==, expected[word]);
        qtest_writel(qts, C3_INTMATRIX + 0xf8 + word * 4, 0);
        value = qtest_readl(qts, C3_INTMATRIX + 0xf8 + word * 4);
        g_assert_cmphex(value, ==, expected[word]);
    }
    qtest_set_irq_in(qts, "/machine/intmatrix", NULL, sources[2], 0);
    expected[1] &= ~1u;
    uint32_t value = qtest_readl(qts, C3_INTMATRIX + 0xfc);
    g_assert_cmphex(value, ==, expected[1]);
    esp_qtest_system_reset(qts);
    for (unsigned word = 0; word < 2; ++word) {
        value = qtest_readl(qts, C3_INTMATRIX + 0xf8 + word * 4);
        g_assert_cmphex(value, ==, 0);
    }
    esp_qtest_quit(qts);
}

static void register_c3_status_tests(void)
{
    if (qtest_has_machine("esp32c3")) {
        qtest_add_func("/esp/intmatrix/esp32c3/raw-status", test_c3_raw_status);
    }
}

ESP_QTEST_SUITE(register_c3_status_tests)

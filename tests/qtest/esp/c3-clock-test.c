/*
 * C3 BT low-power divider register readback only; no Bluetooth transport.
 * Official ESP-IDF v6.1.1 esp32c3/register/soc/system_reg.h supplies the
 * fractional fields omitted from public TRM v1.4 register 16.9.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "qemu/osdep.h"
#include "esp-qtest.h"

#define C3_BT_INT  0x600c0020
#define C3_BT_FRAC 0x600c0024

static void check_c3_clock_reset(QTestState *qts)
{
    uint32_t value = qtest_readl(qts, C3_BT_INT);
    g_assert_cmphex(value, ==, 0xff);
    value = qtest_readl(qts, C3_BT_FRAC);
    g_assert_cmphex(value, ==, 0x02001001);
}

static void test_c3_clock_registers(void)
{
    QTestState *qts = qtest_init("-machine esp32c3");
    uint32_t value;

    check_c3_clock_reset(qts);
    qtest_writel(qts, C3_BT_INT, UINT32_MAX);
    qtest_writel(qts, C3_BT_FRAC, UINT32_MAX);
    value = qtest_readl(qts, C3_BT_INT);
    g_assert_cmphex(value, ==, 0xfff);
    value = qtest_readl(qts, C3_BT_FRAC);
    g_assert_cmphex(value, ==, 0x1fffffff);
    qtest_writel(qts, C3_BT_INT, 0);
    qtest_writel(qts, C3_BT_FRAC, 0);
    value = qtest_readl(qts, C3_BT_INT);
    g_assert_cmphex(value, ==, 0);
    value = qtest_readl(qts, C3_BT_FRAC);
    g_assert_cmphex(value, ==, 0);
    esp_qtest_system_reset(qts);
    check_c3_clock_reset(qts);
    esp_qtest_quit(qts);
}

static void register_c3_clock_tests(void)
{
    if (qtest_has_machine("esp32c3")) {
        qtest_add_func("/esp/clock/esp32c3/bt-registers", test_c3_clock_registers);
    }
}

ESP_QTEST_SUITE(register_c3_clock_tests)

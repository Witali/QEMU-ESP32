/*
 * ESP32-C3 SYSTIMER deadline boundaries.
 * Oracles: ESP32-C3 TRM v1.4, 10.4.2/10.4.3, table 10.4-2.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "qemu/osdep.h"
#include "qemu/timer.h"
#include "hw/sysbus.h"
#include "hw/timer/esp_systimer.h"
#include "esp-qtest.h"

#define C3_SYSTIMER_BASE 0x60023000

static void systimer_write(QTestState *qts, uint32_t reg, uint32_t value)
{
    esp_reg_writel(qts, C3_SYSTIMER_BASE, reg, value);
}

static uint32_t systimer_raw(QTestState *qts)
{
    return esp_reg_readl(qts, C3_SYSTIMER_BASE, A_SYSTIMER_INT_RAW) & 1;
}

static void systimer_load(QTestState *qts, uint32_t value)
{
    systimer_write(qts, A_SYSTIMER_UNIT0_LOAD_HI, 0);
    systimer_write(qts, A_SYSTIMER_UNIT0_LOAD_LO, value);
    systimer_write(qts, A_SYSTIMER_UNIT0_LOAD, 1);
}

static void systimer_target(QTestState *qts, uint32_t value)
{
    systimer_write(qts, A_SYSTIMER_TARGET0_HI, 0);
    systimer_write(qts, A_SYSTIMER_TARGET0_LO, value);
    systimer_write(qts, A_SYSTIMER_COMP0_LOAD, 1);
}

static void test_c3_deadline(void)
{
    QTestState *qts = qtest_init("-machine esp32c3");
    uint32_t enabled = R_SYSTIMER_CONF_TIMER_UNIT0_WORK_EN_MASK |
                       R_SYSTIMER_CONF_TARGET0_WORK_EN_MASK;

    systimer_write(qts, A_SYSTIMER_CONF, 0);
    systimer_load(qts, 0);
    systimer_target(qts, 1);
    systimer_write(qts, A_SYSTIMER_CONF, enabled);
    /* A 16-MHz tick lies at 62.5 ns; integer-ns delivery must not be early. */
    qtest_clock_step(qts, 62);
    g_assert_cmpuint(systimer_raw(qts), ==, 0);
    qtest_clock_step(qts, 1);
    g_assert_cmpuint(systimer_raw(qts), ==, 1);
    esp_qtest_quit(qts);
}

static void test_c3_late_target(void)
{
    QTestState *qts = qtest_init("-machine esp32c3");
    uint32_t enabled = R_SYSTIMER_CONF_TIMER_UNIT0_WORK_EN_MASK |
                       R_SYSTIMER_CONF_TARGET0_WORK_EN_MASK;

    systimer_write(qts, A_SYSTIMER_CONF, 0);
    systimer_load(qts, 100);
    systimer_target(qts, 99);
    systimer_write(qts, A_SYSTIMER_CONF, enabled);
    /* No arbitrary grace interval is specified for an already passed target. */
    qtest_clock_step(qts, 0);
    g_assert_cmpuint(systimer_raw(qts), ==, 1);
    esp_qtest_quit(qts);
}

static void test_c3_period_rearm(void)
{
    QTestState *qts = qtest_init("-machine esp32c3");
    uint32_t enabled = R_SYSTIMER_CONF_TIMER_UNIT0_WORK_EN_MASK |
                       R_SYSTIMER_CONF_TARGET0_WORK_EN_MASK;

    systimer_write(qts, A_SYSTIMER_CONF, 0);
    systimer_load(qts, 0);
    /* Load a period while retaining target mode, then let a target expire. */
    systimer_write(qts, A_SYSTIMER_TARGET0_CONF, 16);
    systimer_target(qts, 1);
    systimer_write(qts, A_SYSTIMER_CONF, enabled);
    qtest_clock_step(qts, 63);
    g_assert_cmpuint(systimer_raw(qts), ==, 1);
    systimer_write(qts, A_SYSTIMER_INT_CLR, 1);
    systimer_write(qts, A_SYSTIMER_TARGET0_CONF,
                    R_SYSTIMER_TARGET0_CONF_PERIOD_MODE_MASK | 16);
    qtest_clock_step(qts, 999);
    g_assert_cmpuint(systimer_raw(qts), ==, 0);
    qtest_clock_step(qts, 1);
    g_assert_cmpuint(systimer_raw(qts), ==, 1);
    systimer_write(qts, A_SYSTIMER_INT_CLR, 1);
    qtest_clock_step(qts, 1000);
    g_assert_cmpuint(systimer_raw(qts), ==, 1);
    esp_qtest_quit(qts);
}

static void register_systimer_tests(void)
{
    if (qtest_has_machine("esp32c3")) {
        qtest_add_func("/esp/systimer/esp32c3/deadline", test_c3_deadline);
        qtest_add_func("/esp/systimer/esp32c3/late-target", test_c3_late_target);
        qtest_add_func("/esp/systimer/esp32c3/period-rearm", test_c3_period_rearm);
    }
}

ESP_QTEST_SUITE(register_systimer_tests)

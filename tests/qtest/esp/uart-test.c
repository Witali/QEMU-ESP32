/*
 * RX FIFO reset, ESP32 TRM v5.9 19.3 and C3 TRM v1.4 26.4.2.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "qemu/osdep.h"
#include "qemu/sockets.h"
#include "hw/char/esp32_uart.h"
#include "esp-qtest.h"

typedef struct {
    const char *machine;
    uint32_t base;
} UartCase;

static void uart_wait_count(QTestState *qts, uint32_t base, unsigned count)
{
    for (unsigned i = 0; i < 1000; ++i) {
        uint32_t status = esp_reg_readl(qts, base, A_UART_STATUS);
        if (FIELD_EX32(status, UART_STATUS, RXFIFO_CNT) == count) {
            return;
        }
        qtest_clock_step(qts, 0);
        g_usleep(1000);
    }
    g_error("UART receive count did not reach %u", count);
}

static void test_uart_reset(const void *data)
{
    const UartCase *c = data;
    g_autofree char *args = g_strdup_printf("-machine %s", c->machine);
    int fd;
    QTestState *qts = qtest_init_with_serial(args, &fd);
    const uint8_t before[] = { 0x27, 0xe1, 0x63 };
    const uint8_t after = 0xa7;
    ssize_t sent;
    uint32_t value;

    sent = send(fd, before, sizeof(before), 0);
    g_assert_cmpint(sent, ==, sizeof(before));
    uart_wait_count(qts, c->base, sizeof(before));
    esp_reg_writel(qts, c->base, A_UART_CONF0, R_UART_CONF0_RXFIFO_RST_MASK);
    esp_reg_writel(qts, c->base, A_UART_CONF0, 0);
    value = esp_reg_readl(qts, c->base, A_UART_STATUS);
    g_assert_cmpuint(FIELD_EX32(value, UART_STATUS, RXFIFO_CNT), ==, 0);

    /* Reset must discard old bytes and restore a usable receive path. */
    sent = send(fd, &after, 1, 0);
    g_assert_cmpint(sent, ==, 1);
    uart_wait_count(qts, c->base, 1);
    value = esp_reg_readl(qts, c->base, A_UART_FIFO);
    g_assert_cmphex(value, ==, after);
    value = esp_reg_readl(qts, c->base, A_UART_STATUS);
    g_assert_cmpuint(FIELD_EX32(value, UART_STATUS, RXFIFO_CNT), ==, 0);
    close(fd);
    esp_qtest_quit(qts);
}

static void test_c3_uart_overflow(void)
{
    int fd;
    QTestState *qts = qtest_init_with_serial(
        "-machine esp32c3 -global driver=esp_soc.uart,property=rx-overflow,value=on",
        &fd);
    uint8_t bytes[256];
    uint32_t value = 0;
    ssize_t sent;

    for (unsigned i = 0; i < sizeof(bytes); ++i) {
        bytes[i] = i;
    }
    sent = send(fd, bytes, sizeof(bytes), 0);
    g_assert_cmpint(sent, ==, sizeof(bytes));
    uart_wait_count(qts, 0x60000000, 128);
    /* A second FIFO worth of line time can arrive without a guest drain. */
    qtest_clock_step(qts, 20000000);
    for (unsigned i = 0; i < 1000; ++i) {
        value = qtest_readl(qts, 0x60000000 + A_UART_INT_RAW);
        if (value & R_UART_INT_RAW_RXFIFO_OVF_MASK) {
            break;
        }
        qtest_clock_step(qts, 0);
        g_usleep(1000);
    }
    g_assert_cmphex(value & R_UART_INT_RAW_RXFIFO_OVF_MASK, ==,
                    R_UART_INT_RAW_RXFIFO_OVF_MASK);
    value = qtest_readl(qts, 0x60000000 + A_UART_STATUS);
    g_assert_cmpuint(FIELD_EX32(value, UART_STATUS, RXFIFO_CNT), ==, 128);
    qtest_writel(qts, 0x60000000 + A_UART_INT_CLR,
                 R_UART_INT_RAW_RXFIFO_OVF_MASK);
    value = qtest_readl(qts, 0x60000000 + A_UART_INT_RAW);
    g_assert_cmphex(value & R_UART_INT_RAW_RXFIFO_OVF_MASK, ==, 0);
    /* Corrupted byte ordering is intentionally not a documentation oracle. */
    qtest_writel(qts, 0x60000000 + A_UART_CONF0, R_UART_CONF0_RXFIFO_RST_MASK);
    qtest_writel(qts, 0x60000000 + A_UART_CONF0, 0);
    value = qtest_readl(qts, 0x60000000 + A_UART_STATUS);
    g_assert_cmpuint(FIELD_EX32(value, UART_STATUS, RXFIFO_CNT), ==, 0);
    close(fd);
    esp_qtest_quit(qts);
}

static void register_uart_tests(void)
{
    static const UartCase cases[] = {
        { "esp32", 0x3ff40000 },
        { "esp32c3", 0x60000000 },
        { "esp32s3", 0x60000000 },
    };

    for (size_t i = 0; i < ARRAY_SIZE(cases); ++i) {
        if (qtest_has_machine(cases[i].machine)) {
            g_autofree char *name = g_strdup_printf("/esp/uart/%s/rx-reset",
                                                    cases[i].machine);
            qtest_add_data_func(name, &cases[i], test_uart_reset);
        }
    }
    if (qtest_has_machine("esp32c3")) {
        qtest_add_func("/esp/uart/esp32c3/overflow", test_c3_uart_overflow);
    }
}

ESP_QTEST_SUITE(register_uart_tests)

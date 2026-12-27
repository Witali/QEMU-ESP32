/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "libqtest.h"

#define UART0 0x60000000
#define UART1 0x60000f00
#define FIFO 0x00
#define RAW 0x04
#define ST 0x08
#define ENA 0x0c
#define CLR 0x10
#define CLKDIV 0x14
#define STATUS 0x1c
#define CONF0 0x20
#define CONF1 0x24
#define LOOPBACK (1 << 14)

static QTestState *start(void)
{
    QTestState *s = qtest_init("-machine esp8266 -serial null -serial null");

    qtest_irq_intercept_out(s, "/machine/soc/uart-irq");
    return s;
}

static void test_uart(void)
{
    QTestState *s = start();

    g_assert_cmphex(qtest_readl(s, UART0 + CLKDIV), ==, 0x2b6);
    g_assert_cmphex(qtest_readl(s, UART0 + CONF0), ==, 0x1c);
    g_assert_cmphex(qtest_readl(s, UART0 + CONF1), ==, 0x6060);
    g_assert_cmphex(qtest_readl(s, UART0 + RAW), ==, 0);
    qtest_writel(s, UART0 + CLKDIV, 0xffffffff);
    g_assert_cmphex(qtest_readl(s, UART0 + CLKDIV), ==, 0xfffff);
    qtest_writel(s, UART0 + CONF0, 0x1c | LOOPBACK);
    qtest_writel(s, UART0 + CONF1, 0x6002);
    qtest_writel(s, UART0 + ENA, 1);
    for (int i = 0; i < 2; i++) {
        qtest_writel(s, UART0 + FIFO, i);
    }
    g_assert_cmphex(qtest_readl(s, UART0 + RAW) & 1, ==, 0);
    g_assert_false(qtest_get_irq(s, 0));
    qtest_writel(s, UART0 + FIFO, 2);
    g_assert_cmphex(qtest_readl(s, UART0 + ST), ==, 1);
    g_assert_true(qtest_get_irq(s, 0));
    qtest_writel(s, UART0 + ENA, 0);
    g_assert_cmphex(qtest_readl(s, UART0 + ST), ==, 0);
    g_assert_cmphex(qtest_readl(s, UART0 + RAW) & 1, ==, 1);
    g_assert_false(qtest_get_irq(s, 0));
    for (int i = 0; i < 3; i++) {
        g_assert_cmphex(qtest_readl(s, UART0 + FIFO), ==, i);
    }
    qtest_writel(s, UART0 + CLR, 0x1ff);
    g_assert_cmphex(qtest_readl(s, UART0 + RAW), ==, 0);

    for (int i = 0; i < 129; i++) {
        qtest_writel(s, UART0 + FIFO, i);
    }
    g_assert_cmphex(qtest_readl(s, UART0 + STATUS) & 0xff, ==, 128);
    g_assert_cmphex(qtest_readl(s, UART0 + RAW) & (1 << 4), ==, 1 << 4);
    for (int i = 0; i < 128; i++) {
        g_assert_cmphex(qtest_readl(s, UART0 + FIFO), ==, i);
    }
    g_assert_cmphex(qtest_readl(s, UART0 + STATUS), ==, 0);
    qtest_writel(s, UART0 + ENA, 1);
    qtest_writel(s, UART0 + FIFO, 0x55);
    qtest_writel(s, UART0 + CONF0, 0x1c | (1 << 17));
    g_assert_cmphex(qtest_readl(s, UART0 + STATUS), ==, 0);

    qtest_qmp_assert_success(s, "{ 'execute': 'system_reset' }");
    qtest_qmp_eventwait(s, "RESET");
    g_assert_cmphex(qtest_readl(s, UART0 + RAW), ==, 0);
    g_assert_cmphex(qtest_readl(s, UART0 + ENA), ==, 0);
    g_assert_cmphex(qtest_readl(s, UART0 + STATUS), ==, 0);
    g_assert_cmphex(qtest_readl(s, UART0 + CLKDIV), ==, 0x2b6);
    g_assert_false(qtest_get_irq(s, 0));
    qtest_quit(s);
}

static void test_shared_irq(void)
{
    QTestState *s = start();

    for (int i = 0; i < 2; i++) {
        uint32_t base = i ? UART1 : UART0;

        qtest_writel(s, base + ENA, 2);
        qtest_writel(s, base + FIFO, 'A' + i);
        g_assert_cmphex(qtest_readl(s, base + ST), ==, 2);
    }
    qtest_writel(s, UART0 + CLR, 2);
    g_assert_true(qtest_get_irq(s, 0));
    qtest_writel(s, UART1 + CLR, 2);
    g_assert_false(qtest_get_irq(s, 0));
    qtest_writel(s, UART1 + CONF0, 0x1c | LOOPBACK);
    qtest_writel(s, UART1 + FIFO, 0x5a);
    g_assert_cmphex(qtest_readl(s, UART1 + STATUS) & 0xff, ==, 0);
    qtest_quit(s);
}

static void test_memory(void)
{
    static const uint32_t edges[] = {
        0x3ffe8000, 0x3ffffffc, 0x40100000, 0x40107ffc,
    };
    QTestState *s = start();

    for (int i = 0; i < ARRAY_SIZE(edges); i++) {
        qtest_writel(s, edges[i], 0x12345678 + i);
        g_assert_cmphex(qtest_readl(s, edges[i]), ==, 0x12345678 + i);
    }
    qtest_writel(s, 0x40000080, 0xdeadbeef);
    g_assert_cmphex(qtest_readl(s, 0x40000080), ==, 0);
    qtest_writel(s, 0x40108000, 0xdeadbeef);
    g_assert_cmphex(qtest_readl(s, 0x40108000), !=, 0xdeadbeef);
    qtest_quit(s);
}

int main(int argc, char **argv)
{
    g_test_init(&argc, &argv, NULL);
    qtest_add_func("/esp8266/uart/fifo-reset", test_uart);
    qtest_add_func("/esp8266/uart/shared-irq", test_shared_irq);
    qtest_add_func("/esp8266/memory", test_memory);
    return g_test_run();
}

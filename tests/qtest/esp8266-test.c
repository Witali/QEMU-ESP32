/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"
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
#define CACHE_CTRL 0x3ff0000c
#define CACHE_BASE 0x40200000
#define CACHE_ENABLE (1 << 8)
#define CACHE_2M (1 << 24)
#define CACHE_HIGH (1 << 25)
#define MIB 0x100000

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

static void test_cache(void)
{
    g_autofree char *filename = NULL;
    g_autofree char *quoted = NULL;
    g_autofree uint8_t *image = g_malloc0(8 * MIB);
    GError *error = NULL;
    int fd = g_file_open_tmp("esp8266-cache-XXXXXX", &filename, &error);
    QTestState *s;

    g_assert_no_error(error);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    for (int bank = 0; bank < 8; bank++) {
        /* Independent sentinels at both ends of every physical MiB. */
        stl_le_p(image + bank * MIB, 0x82660010 + bank);
        stl_le_p(image + (bank + 1) * MIB - 4, 0x826600e0 + bank);
    }
    g_assert_true(g_file_set_contents(filename, (char *)image,
                                     8 * MIB, &error));
    g_assert_no_error(error);
    quoted = g_shell_quote(filename);
    s = qtest_initf("-machine esp8266 -serial null -serial null "
                    "-drive if=mtd,format=raw,readonly=on,file=%s", quoted);
    g_assert_cmphex(qtest_readl(s, CACHE_CTRL), ==, 0);

    for (int segment = 0; segment < 4; segment++) {
        for (int high = 0; high < 2; high++) {
            int bank = segment * 2 + high;

            qtest_writel(s, CACHE_CTRL, CACHE_ENABLE | (segment << 16) |
                          (high ? CACHE_HIGH : 0));
            g_assert_cmphex(qtest_readl(s, CACHE_BASE), ==, 0x82660010 + bank);
            g_assert_cmphex(qtest_readl(s, CACHE_BASE + MIB - 4), ==,
                            0x826600e0 + bank);
            qtest_writel(s, CACHE_BASE, 0xdeadbeef);
            g_assert_cmphex(qtest_readl(s, CACHE_BASE), ==, 0x82660010 + bank);
        }
        /* The high-half bit is ignored in the documented two-MiB mode. */
        qtest_writel(s, CACHE_CTRL, CACHE_ENABLE | CACHE_2M | CACHE_HIGH |
                      (segment << 16));
        g_assert_cmphex(qtest_readl(s, CACHE_BASE), ==,
                        0x82660010 + segment * 2);
        g_assert_cmphex(qtest_readl(s, CACHE_BASE + MIB), ==,
                        0x82660011 + segment * 2);
        g_assert_cmphex(qtest_readl(s, CACHE_BASE + 2 * MIB - 4), ==,
                        0x826600e1 + segment * 2);
    }
    qtest_writel(s, CACHE_CTRL, 0);
    g_assert_cmphex(qtest_readl(s, CACHE_BASE), !=, 0x82660016);
    qtest_writel(s, CACHE_CTRL, CACHE_ENABLE);
    g_assert_cmphex(qtest_readl(s, CACHE_BASE), ==, 0x82660010);
    qtest_qmp_assert_success(s, "{ 'execute': 'system_reset' }");
    qtest_qmp_eventwait(s, "RESET");
    g_assert_cmphex(qtest_readl(s, CACHE_CTRL), ==, 0);
    g_assert_cmphex(qtest_readl(s, CACHE_BASE), !=, 0x82660010);
    qtest_writel(s, CACHE_CTRL, CACHE_ENABLE);
    g_assert_cmphex(qtest_readl(s, CACHE_BASE), ==, 0x82660010);
    qtest_quit(s);
    unlink(filename);
}

int main(int argc, char **argv)
{
    g_test_init(&argc, &argv, NULL);
    qtest_add_func("/esp8266/uart/fifo-reset", test_uart);
    qtest_add_func("/esp8266/uart/shared-irq", test_shared_irq);
    qtest_add_func("/esp8266/memory", test_memory);
    qtest_add_func("/esp8266/cache/banks-readonly-reset", test_cache);
    return g_test_run();
}

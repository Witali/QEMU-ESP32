/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"
#include "libqtest.h"
#include "qapi/qmp/qdict.h"

#define UART0 0x60000000
#define UART1 0x60000f00
/* Independent address oracle from ROM rtc_intr_handler/ets_rtc_int_register. */
#define RTC_INT_ENABLE 0x60000720
#define RTC_INT_CLEAR 0x60000724
#define RTC_INT_STATUS 0x60000728
#define RTC_ALARM 0x60000704
#define RTC_COUNTER 0x6000071c
#define RTC_TICK_NS 5750ULL
#define RTC_GPIO_OUT 0x60000768
#define RTC_GPIO_ENABLE 0x60000774
#define RTC_GPIO_INPUT 0x6000078c
#define RTC_GPIO_CONF 0x60000790
#define RTC_GPIO_PAD 0x600007a0
#define RTC_POWER_PROFILE 0x60000740
#define RTC_BB_PROFILE 0x60000744
#define RTC_POWER_CONTROL 0x60000700
#define RTC_CLOCK_WAIT 0x6000070c
#define RTC_CLOCK_POWER 0x60000710
#define RTC_SDK_RF_INIT_CLOCK_PROFILE 0xf2000000U
#define RTC_WAKE_PAD 0x600007a8
/* Independent SDK address/sequence oracle; opaque fields stay unnamed. */
#define DPORT_PERIPHERAL_CONTROL 0x3ff00018
#define DPORT_UART_PIN_SWAP 0x3ff00028
#define DPORT_WDT_CLOCK_GATED (1U << 3)
#define UART0_PIN_SWAP (1U << 2)
#define DPORT_SDK_RESTART_PROFILE 0xffff00ffU
#define DPORT_SDK_RESTART_PULSE 0x7700U
#define SAR_CLOCK_PROFILE 0x60000d40
#define SAR_SDK_BBPLL_BEGIN 8
#define SAR_SDK_BBPLL_END 4
/* SDK instruction-sequence names, not established silicon bit meanings. */
#define SAR_SDK_CONTROL 0x60000d48
#define SAR_SDK_BB_EVM_PULSE (1U << 0)
#define SAR_SDK_RESTART_PULSE (1U << 1)
#define SAR_UNSUPPORTED_CONTROL_BIT (1U << 2)
#define RTC_PULSE_RESET_GUARD 0x60000730
#define PULSE_RESET_GUARD_VALUE 0x12345678
/* Bound SDK phy_get_bb_evm: EXTUI16,13 after a 32-bit read. */
#define PHY_SDK_BB_SAMPLE 0x60009800
#define PHY_SDK_BB_SAMPLE_SHIFT 16
#define PHY_SDK_BB_SAMPLE_MAX 0x1fffU
#define PHY_SDK_BB_SAMPLE_FIXTURE 0x15a3U
#define PHY_CONFIG_WORD 0x60009d74
#define PHY_CONFIG_SDK_DEFAULT 0xeab4d027U
/* Independent ant_switch_init tail oracle, not physical RF field names. */
#define PHY_ANT_SET_WORD 0x60009b00
#define PHY_ANT_FIELD_WORD 0x60009b08
#define PHY_ANT_SELECT_WORD 0x60009a28
#define PHY_ANT_SET_VALUE (1U << 23)
#define PHY_ANT_UNREVIEWED_BIT (1U << 28)
#define PHY_ANT_FIELD_KEEP 0xffffc3ffU
#define PHY_ANT_FIELD_VALUE 0x800U
#define PHY_ANT_SELECT_VALUE 2U
#define PHY_ANT_UNMAPPED_GAP 0x60009b04
/* Independent SDK RF-init word oracle, without physical field names. */
#define PHY_RF_INIT_WORD 0x600005e8
/* Independent ELF/ROM oracle; bit31 is polled by ROM, not auto-completed. */
#define PHY_PBUS_WORD 0x600005a0
#define PHY_PBUS_SDK_KEEP 0xe0ffffffU
#define PHY_PBUS_SDK_FIELD 0x1c000000U
#define PHY_PBUS_ROM_WAIT_BIT (1U << 31)
#define PHY_PBUS_FIXTURE_SEED 0xa5234567U
/* Independent SDK literal/mask oracle; ROM tests bit1 at this same address. */
#define PHY_MAC_CONTROL 0x3ff20c70
#define PHY_MAC_CLEAR_BIT1 (1U << 1)
#define PHY_MAC_KEEP 0xfffffffdU
#define PHY_MAC_FIXTURE 0xa5234567U
/* Independent ordinary-SDK literals and masks for the PBUS mode subset. */
#define PHY_PBUS_CONTROL 0x60000594
#define PHY_PBUS_MODE_BIT (1U << 0)
#define PHY_PBUS_COMPANION 0x60009b08
#define PHY_PBUS_COMPANION_BIT (1U << 27)
#define PHY_PBUS_STATUS_FIXTURE 0xa1234567U
#define PHY_PBUS_DATA_BASE 0x600005a4
#define PHY_PBUS_IDLE_STATUS 0x1c000000U
#define PHY_PBUS_DATA_RESERVED 0xf8000000U
/* Independent literals/masks from the retained SDK start/stop_dig_rx bodies. */
#define PHY_DIG_RX_CONTROL 0x60009a2c
#define PHY_DIG_RX_TOGGLE 0x60009b60
#define PHY_DIG_RX_CONTROL_BIT (1U << 19)
#define PHY_DIG_RX_TOGGLE_BIT (1U << 0)
#define PHY_DIG_RX_CONTROL_FIXTURE 0xa52b4567U
#define PHY_DIG_RX_TOGGLE_FIXTURE 0xb61234f0U
/* Exact SDK 0x60000598 RMW; physical field meanings are not established. */
#define PHY_RF_FIELD_WORD 0x60000598
#define PHY_RF_FIELD_KEEP 0xcfffffffU
#define PHY_RF_FIELD_VALUE 0x10000000U
#define PHY_RF_FIELD_MASK 0x30000000U
#define PHY_RF_FIELD_PRESERVED_HIGH_BITS 0xc0000000U
#define PHY_RF_FIELD_FIXTURE 0xb5234567U
#define PHY_RF_INIT_VALUE (1U << 23)
#define PHY_RF_INIT_CLEAR23_24 0xfe7fffffU
#define PHY_RF_INIT_CLEAR27 0xf7ffffffU
#define PHY_RF_INIT_SOURCE_FIELDS (PHY_RF_INIT_VALUE | (1U << 24) | (1U << 27))
/* Fixed synthetic fixture, not a board sample. */
#define PHY_RF_INIT_FIXTURE_SEED 0x28123456U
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
#define CACHE_FLUSH (1 << 0)
#define CACHE_FLUSH_DONE (1 << 1)
#define CACHE_ENABLE (1 << 8)
#define CACHE_2M (1 << 24)
#define CACHE_HIGH (1 << 25)
#define MIB 0x100000
#define GPIO 0x60000300
#define GPIO_PIN(n) (GPIO + 0x28 + (n) * 4)
#define IO_GPIO4 0x6000083c
#define P4 (1U << 4)
#define P5 (1U << 5)
#define SPI0 0x60000200
#define SPI1 0x60000100
#define SPI_W0 0x40
#define SPI_SLAVE 0x30
#define SPI_DONE (1U << 4)
#define SPI_ENABLE (1U << 9)
#define WDT 0x60000900
#define WDT_UNIT_NS 800000ULL /* Official SDK: 2^n * 0.8 ms. */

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

static void test_uart_byte_fifo(void)
{
    QTestState *s = qtest_init("-machine esp8266 "
        "-chardev ringbuf,id=u0,size=16 -serial chardev:u0 "
        "-chardev ringbuf,id=u1,size=16 -serial chardev:u1");
    QDict *response;

    qtest_writeb(s, UART0 + FIFO, 'A');
    qtest_writel(s, UART0 + FIFO, 0x12340042); /* One low byte, not four. */
    qtest_writew(s, UART0 + FIFO, 'X'); /* Halfword remains unqualified. */
    qtest_writeb(s, UART0 + FIFO + 1, 'Y');
    response = qtest_qmp(s, "{ 'execute': 'ringbuf-read', 'arguments': {"
                           "'device': 'u0', 'size': 16 } }");
    g_assert_cmpstr(qdict_get_str(response, "return"), ==, "AB");
    qobject_unref(response);
    qtest_writel(s, UART0 + CONF0, 0x1c | LOOPBACK);
    qtest_writeb(s, UART0 + FIFO, 'Z');
    g_assert_cmphex(qtest_readl(s, UART0 + STATUS) & 0xff, ==, 1);
    g_assert_cmphex(qtest_readb(s, UART0 + FIFO), ==, 'Z');
    g_assert_cmphex(qtest_readl(s, UART0 + STATUS) & 0xff, ==, 0);
    g_assert_cmphex(qtest_readl(s, UART0 + FIFO), ==, 0);
    qtest_writeb(s, UART0 + CLKDIV, 0);
    qtest_writew(s, UART0 + CONF0, 0);
    g_assert_cmphex(qtest_readl(s, UART0 + CLKDIV), ==, 0x2b6);
    g_assert_cmphex(qtest_readl(s, UART0 + CONF0), ==, 0x1c | LOOPBACK);
    qtest_writeb(s, UART1 + FIFO, 'D');
    qtest_writel(s, UART1 + FIFO, 'E');
    response = qtest_qmp(s, "{ 'execute': 'ringbuf-read', 'arguments': {"
                           "'device': 'u1', 'size': 16 } }");
    g_assert_cmpstr(qdict_get_str(response, "return"), ==, "DE");
    qobject_unref(response);
    g_assert_cmphex(qtest_readb(s, UART1 + FIFO), ==, 0);
    qtest_quit(s);
}

static void test_uart_timestamps(void)
{
    g_autofree char *filename = NULL;
    g_autofree char *log = NULL;
    g_auto(GStrv) lines = NULL;
    GError *error = NULL;
    QDict *response;
    QTestState *s;
    int fd = g_file_open_tmp("esp8266-uart-time-XXXXXX", &filename, &error);

    g_assert_no_error(error);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    s = qtest_initf("-machine esp8266 -serial null -serial null "
                    "-d guest_errors -D \"%s\"", filename);
    response = qtest_qmp(s, "{ 'execute': 'qom-get', 'arguments': {"
        "'path': '/machine/soc/uart0', 'property': 'trace-timestamps' } }");
    g_assert_true(qdict_haskey(response, "return"));
    g_assert_false(qdict_get_bool(response, "return"));
    qobject_unref(response);
    qtest_writeb(s, UART0 + FIFO, '\n');
    qtest_quit(s);
    g_assert_true(g_file_get_contents(filename, &log, NULL, &error));
    g_assert_no_error(error);
    g_assert_null(strstr(log, "diagnostic line"));
    g_clear_pointer(&log, g_free);

    s = qtest_initf("-machine esp8266 "
                    "-chardev ringbuf,id=u0,size=16 -serial chardev:u0 "
                    "-chardev ringbuf,id=u1,size=16 -serial chardev:u1 "
                    "-global driver=esp8266.uart,property=trace-timestamps,"
                    "value=on -d guest_errors -D \"%s\"", filename);
    qtest_writeb(s, UART0 + FIFO, 'A');
    qtest_writeb(s, UART0 + FIFO, '\n');
    qtest_clock_step(s, 1234567);
    qtest_writeb(s, UART0 + FIFO, '\n');
    qtest_writeb(s, UART1 + FIFO, '\n');
    qtest_writel(s, UART0 + CONF0, 0x1c | LOOPBACK);
    qtest_writeb(s, UART0 + FIFO, '\n'); /* Not sent to a host backend. */
    g_assert_cmphex(qtest_readb(s, UART0 + FIFO), ==, '\n');
    response = qtest_qmp(s, "{ 'execute': 'ringbuf-read', 'arguments': {"
                           "'device': 'u0', 'size': 16 } }");
    g_assert_cmpstr(qdict_get_str(response, "return"), ==, "A\n\n");
    qobject_unref(response);
    qtest_quit(s);
    g_assert_true(g_file_get_contents(filename, &log, NULL, &error));
    g_assert_no_error(error);
    /* QEMU's Windows text log uses CRLF; timestamp values stay exact. */
    lines = g_strsplit(log, "\n", -1);
    g_assert_cmpuint(g_strv_length(lines), ==, 4);
    g_assert_cmpstr(g_strchomp(lines[0]), ==,
        "esp8266.uart: diagnostic line tx-only=0 virtual-ns=0");
    g_assert_cmpstr(g_strchomp(lines[1]), ==,
        "esp8266.uart: diagnostic line tx-only=0 virtual-ns=1234567");
    g_assert_cmpstr(g_strchomp(lines[2]), ==,
        "esp8266.uart: diagnostic line tx-only=1 virtual-ns=1234567");
    g_assert_cmpstr(lines[3], ==, "");
    unlink(filename);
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
    s = qtest_initf("-machine esp8266 -serial null -serial null "
                    "-drive \"if=mtd,format=raw,readonly=on,file=%s\"",
                    filename);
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

static uint64_t qom_uint(QTestState *s, const char *path, const char *property)
{
    QDict *response = qtest_qmp(s,
        "{ 'execute': 'qom-get', 'arguments': { 'path': %s, 'property': %s } }",
        path, property);
    uint64_t value;

    g_assert_true(qdict_haskey(response, "return"));
    value = qdict_get_int(response, "return");
    qobject_unref(response);
    return value;
}

static unsigned iomux_function(QTestState *s, unsigned gpio)
{
    g_autofree char *property = g_strdup_printf("gpio%u-function", gpio);

    return qom_uint(s, "/machine/soc/iomux", property);
}

static void test_iomux(void)
{
    /* Official GPIO-indexed addresses, independent of device register order. */
    static const uint32_t registers[] = {
        0x60000834, 0x60000818, 0x60000838, 0x60000814,
        0x6000083c, 0x60000840, 0x6000081c, 0x60000820,
        0x60000824, 0x60000828, 0x6000082c, 0x60000830,
        0x60000804, 0x60000808, 0x6000080c, 0x60000810,
    };
    static const uint32_t encodings[] = {
        0x00, 0x10, 0x20, 0x30, 0x100, 0x110, 0x120, 0x130,
    };
    QTestState *s = start();

    for (int gpio = 0; gpio < ARRAY_SIZE(registers); gpio++) {
        g_assert_cmphex(qtest_readl(s, registers[gpio]), ==, 0);
        g_assert_cmpuint(iomux_function(s, gpio), ==, 0);
        for (int function = 0; function < ARRAY_SIZE(encodings); function++) {
            uint32_t value = 0xcf | encodings[function];

            qtest_writel(s, registers[gpio], value);
            g_assert_cmphex(qtest_readl(s, registers[gpio]), ==, value);
            g_assert_cmpuint(iomux_function(s, gpio), ==, function);
        }
        /* Reserved bits cannot change the documented latch fields. */
        qtest_writel(s, registers[gpio], 0xffffffff);
        g_assert_cmphex(qtest_readl(s, registers[gpio]), ==, 0x1ff);
    }
    qtest_writel(s, 0x60000800, 0xffffffff);
    g_assert_cmphex(qtest_readl(s, 0x60000800), ==, 0x300);
    qtest_qmp_assert_success(s, "{ 'execute': 'system_reset' }");
    qtest_qmp_eventwait(s, "RESET");
    g_assert_cmphex(qtest_readl(s, 0x60000800), ==, 0);
    for (int gpio = 0; gpio < ARRAY_SIZE(registers); gpio++) {
        g_assert_cmphex(qtest_readl(s, registers[gpio]), ==, 0);
        g_assert_cmpuint(iomux_function(s, gpio), ==, 0);
    }
    qtest_quit(s);
}

static QTestState *start_gpio(void)
{
    QTestState *s = qtest_init("-machine esp8266 -serial null -serial null");

    qtest_irq_intercept_out_named(s, "/machine/soc/gpio", "sysbus-irq");
    return s;
}

static void gpio_input(QTestState *s, int pin, int level)
{
    qtest_set_irq_in(s, "/machine/soc/gpio", "pin", pin, level);
}

static void gpio_reset(QTestState *s)
{
    qtest_qmp_assert_success(s, "{ 'execute': 'system_reset' }");
    qtest_qmp_eventwait(s, "RESET");
}

static void test_gpio_pads_straps(void)
{
    QTestState *s = start_gpio();

    g_assert_cmphex(qtest_readl(s, GPIO + 0x18), ==, 0x00030005);
    gpio_input(s, 0, 0);
    g_assert_cmphex(qtest_readl(s, GPIO + 0x18), ==, 0x00030004);
    gpio_reset(s);
    g_assert_cmphex(qtest_readl(s, GPIO + 0x18), ==, 0x00010004);
    gpio_input(s, 0, 1);
    gpio_input(s, 15, 1);
    gpio_reset(s);
    g_assert_cmphex(qtest_readl(s, GPIO + 0x18), ==, 0x00078005);
    gpio_input(s, 15, 0);
    gpio_reset(s);
    g_assert_cmphex(qtest_readl(s, GPIO + 0x18), ==, 0x00030005);

    qtest_writel(s, GPIO, 0xa55a0010);
    qtest_writel(s, GPIO + 0x04, P5);
    g_assert_cmphex(qtest_readl(s, GPIO), ==, 0xa55a0030);
    qtest_writel(s, GPIO + 0x08, P4);
    g_assert_cmphex(qtest_readl(s, GPIO), ==, 0xa55a0020);
    qtest_writel(s, GPIO + 0x0c, 0x3f0030);
    g_assert_cmphex(qom_uint(s, "/machine/soc/gpio", "output-levels"), ==, P5);
    g_assert_cmphex(qom_uint(s, "/machine/soc/gpio", "output-enabled"), ==,
                    P4 | P5);
    qtest_writel(s, IO_GPIO4, 0x10);  /* GPIO4 selects its clock function. */
    g_assert_cmphex(qom_uint(s, "/machine/soc/gpio", "output-enabled"), ==, P5);
    qtest_writel(s, IO_GPIO4, 0x80);  /* GPIO mode with pull-up. */
    qtest_writel(s, GPIO + 0x14, P5);
    qtest_writel(s, GPIO_PIN(4), 4); /* Open drain. */
    qtest_writel(s, GPIO + 0x04, P4);
    g_assert_cmphex(qom_uint(s, "/machine/soc/gpio", "output-enabled"), ==, 0);
    g_assert_cmphex(qtest_readl(s, GPIO + 0x18) & P4, ==, P4);
    qtest_writel(s, GPIO + 0x08, P4);
    g_assert_cmphex(qom_uint(s, "/machine/soc/gpio", "output-enabled"), ==, P4);
    g_assert_cmphex(qtest_readl(s, GPIO + 0x18) & P4, ==, 0);
    qtest_writel(s, GPIO + 0x04, P4);
    gpio_input(s, 4, 0);
    g_assert_cmphex(qtest_readl(s, GPIO + 0x18) & P4, ==, 0);
    gpio_input(s, 4, -1); /* Release external drive; pull-up is effective. */
    g_assert_cmphex(qtest_readl(s, GPIO + 0x18) & P4, ==, P4);
    qtest_writel(s, IO_GPIO4, 0x40); /* Pull-down replaces pull-up. */
    g_assert_cmphex(qtest_readl(s, GPIO + 0x18) & P4, ==, 0);
    qtest_writel(s, GPIO + 0x18, 0xffffffff);
    g_assert_cmphex(qtest_readl(s, GPIO + 0x18) >> 16, ==, 3);
    qtest_writel(s, GPIO_PIN(4), 0xffffffff);
    g_assert_cmphex(qtest_readl(s, GPIO_PIN(4)), ==, 0x785);
    gpio_reset(s);
    g_assert_cmphex(qtest_readl(s, GPIO), ==, 0);
    g_assert_cmphex(qtest_readl(s, GPIO + 0x0c), ==, 0);
    g_assert_cmphex(qtest_readl(s, GPIO + 0x1c), ==, 0);
    g_assert_cmphex(qtest_readl(s, GPIO_PIN(4)), ==, 0);
    g_assert_cmphex(qtest_readl(s, GPIO + 0x18), ==, 0x00030005);
    g_assert_false(qtest_get_irq(s, 0));
    qtest_quit(s);
}

static void test_gpio_interrupts(void)
{
    QTestState *s = start_gpio();

    gpio_input(s, 4, 0);
    qtest_writel(s, GPIO_PIN(4), 1 << 7); /* Rising edge. */
    gpio_input(s, 4, 1);
    g_assert_true(qtest_get_irq(s, 0));
    g_assert_cmphex(qtest_readl(s, GPIO + 0x1c), ==, P4);
    qtest_writel(s, GPIO + 0x24, P4);
    g_assert_false(qtest_get_irq(s, 0));
    qtest_writel(s, GPIO_PIN(4), 2 << 7); /* Falling edge. */
    gpio_input(s, 4, 0);
    g_assert_true(qtest_get_irq(s, 0));
    qtest_writel(s, GPIO + 0x24, P4);
    g_assert_false(qtest_get_irq(s, 0));
    qtest_writel(s, GPIO_PIN(4), 3 << 7); /* Both edges. */
    gpio_input(s, 4, 1);
    g_assert_true(qtest_get_irq(s, 0));
    qtest_writel(s, GPIO + 0x24, P4);
    gpio_input(s, 4, 0);
    g_assert_true(qtest_get_irq(s, 0));
    qtest_writel(s, GPIO + 0x24, P4);
    qtest_writel(s, GPIO_PIN(4), 4 << 7); /* Low level. */
    g_assert_true(qtest_get_irq(s, 0));
    qtest_writel(s, GPIO + 0x24, P4);
    g_assert_true(qtest_get_irq(s, 0)); /* Active level reasserts. */
    gpio_input(s, 4, 1);
    qtest_writel(s, GPIO + 0x24, P4);
    g_assert_false(qtest_get_irq(s, 0));
    qtest_writel(s, GPIO_PIN(4), 5 << 7); /* High level. */
    g_assert_true(qtest_get_irq(s, 0));
    qtest_writel(s, GPIO + 0x24, P4);
    g_assert_true(qtest_get_irq(s, 0));
    gpio_input(s, 4, 0);
    qtest_writel(s, GPIO + 0x24, P4);
    g_assert_false(qtest_get_irq(s, 0));
    qtest_writel(s, GPIO_PIN(4), 0);
    gpio_input(s, 4, 1);
    g_assert_false(qtest_get_irq(s, 0));
    qtest_writel(s, GPIO + 0x20, 1U << 16);
    g_assert_false(qtest_get_irq(s, 0)); /* GPIO16 belongs to RTC. */
    qtest_writel(s, GPIO + 0x20, P4 | P5);
    g_assert_true(qtest_get_irq(s, 0));
    qtest_writel(s, GPIO + 0x24, P4);
    g_assert_true(qtest_get_irq(s, 0));
    qtest_writel(s, GPIO + 0x24, P5);
    g_assert_false(qtest_get_irq(s, 0));
    qtest_writel(s, GPIO + 0x1c, P4);
    g_assert_true(qtest_get_irq(s, 0));
    gpio_reset(s);
    g_assert_cmphex(qtest_readl(s, GPIO + 0x1c), ==, 0);
    g_assert_false(qtest_get_irq(s, 0));
    g_assert_cmphex(qtest_readl(s, GPIO + 0x18) & P4, ==, P4);
    qtest_quit(s);
}

static void test_rtc_status_store(void)
{
    for (int boot = 0; boot < 2; boot++) {
        QTestState *s = start();

        g_assert_cmphex(qtest_readl(s, 0x60000714), ==, 1);
        g_assert_cmphex(qtest_readl(s, 0x60000718), ==, 0);
        qtest_writel(s, 0x60000714, 0xffffffff);
        qtest_writel(s, 0x60000718, 0xffffffff);
        g_assert_cmphex(qtest_readl(s, 0x60000714), ==, 1);
        g_assert_cmphex(qtest_readl(s, 0x60000718), ==, 0);
        for (int i = 0; i < 4; i++) {
            g_assert_cmphex(qtest_readl(s, 0x60000730 + i * 4), ==, 0);
            qtest_writel(s, 0x60000730 + i * 4, 0xa5b60000U | i);
        }
        for (int reset = 0; reset < 2; reset++) {
            gpio_reset(s);
            g_assert_cmphex(qtest_readl(s, 0x60000714), ==, 1);
            for (int i = 0; i < 4; i++) {
                g_assert_cmphex(qtest_readl(s, 0x60000730 + i * 4), ==,
                                0xa5b60000U | i);
            }
        }
        qtest_quit(s);
    }
}

static void test_rtc_control_subset(void)
{
    QTestState *s = start();

    g_assert_cmphex(qtest_readl(s, 0x60000708), ==, 0);
    qtest_writel(s, 0x60000708, 1U << 21);
    g_assert_cmphex(qtest_readl(s, 0x60000708), ==, 1U << 21);
    /* Unsupported sleep/control writes fail without modifying the latch. */
    qtest_writel(s, 0x60000708, 1U << 20);
    g_assert_cmphex(qtest_readl(s, 0x60000708), ==, 1U << 21);
    gpio_reset(s);
    g_assert_cmphex(qtest_readl(s, 0x60000708), ==, 1U << 21);
    qtest_writel(s, 0x60000708, qtest_readl(s, 0x60000708) & ~(1U << 21));
    g_assert_cmphex(qtest_readl(s, 0x60000708), ==, 0);
    qtest_quit(s);
}

static void test_rtc_ram(void)
{
    const uint32_t base = 0x60001000;
    const unsigned words = 0x400 / 4;

    for (int boot = 0; boot < 2; boot++) {
        QTestState *s = start();

        for (unsigned i = 0; i < words; i++) {
            g_assert_cmphex(qtest_readl(s, base + i * 4), ==, 0);
            qtest_writel(s, base + i * 4, 0x82660000U + i);
        }
        /* Adjacent unmapped writes cannot wrap into either end of RTC RAM. */
        qtest_writel(s, base - 4, 0xdeadbeef);
        qtest_writel(s, base + 0x400, 0xdeadbeef);
        for (int reset = 0; reset < 2; reset++) {
            gpio_reset(s);
            for (unsigned i = 0; i < words; i++) {
                g_assert_cmphex(qtest_readl(s, base + i * 4), ==,
                                0x82660000U + i);
            }
        }
        /* RTC contents do not alias DRAM, IRAM or the four scratch words. */
        qtest_writel(s, 0x60001104, 0x10203040);
        qtest_writel(s, 0x3ffe8000, 0xdeadbeef);
        qtest_writel(s, 0x40100000, 0xdeadbeef);
        qtest_writel(s, 0x60000730, 0xdeadbeef);
        g_assert_cmphex(qtest_readl(s, 0x60001104), ==, 0x10203040);
        g_assert_cmphex(qtest_readl(s, 0x60001200), ==, 0x82660080);
        qtest_quit(s);
    }
}

static void test_rtc_interrupts(void)
{
    for (int boot = 0; boot < 2; boot++) {
        QTestState *s = qtest_init("-machine esp8266 "
                                  "-serial null -serial null");

        qtest_irq_intercept_out_named(s, "/machine/soc/rtc", "sysbus-irq");
        g_assert_cmphex(qtest_readl(s, RTC_INT_ENABLE), ==, 0);
        g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 0);
        g_assert_false(qtest_get_irq(s, 0));
        /* Independent causes latch even while their CPU output is masked. */
        qtest_set_irq_in(s, "/machine/soc/rtc", "event", 0, 1);
        qtest_set_irq_in(s, "/machine/soc/rtc", "event", 2, 1);
        g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 5);
        g_assert_false(qtest_get_irq(s, 0));
        qtest_writel(s, RTC_INT_ENABLE, 1);
        g_assert_true(qtest_get_irq(s, 0));
        qtest_writel(s, RTC_INT_CLEAR, 0);
        g_assert_true(qtest_get_irq(s, 0));
        qtest_writel(s, RTC_INT_CLEAR, 1);
        g_assert_false(qtest_get_irq(s, 0));
        g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 4);
        g_assert_cmphex(qtest_readl(s, RTC_INT_CLEAR), ==, 0);
        qtest_writel(s, RTC_INT_ENABLE, 4);
        g_assert_true(qtest_get_irq(s, 0));
        qtest_writel(s, RTC_INT_ENABLE, 8); /* Unknown enables are rejected. */
        g_assert_cmphex(qtest_readl(s, RTC_INT_ENABLE), ==, 4);
        qtest_writel(s, RTC_INT_STATUS, 0); /* Status is read-only. */
        g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 4);
        qtest_writel(s, RTC_INT_STATUS + 4, 0xffffffff);
        /* No partial-word acknowledgement. */
        qtest_writeb(s, RTC_INT_CLEAR, 4);
        g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 4);
        gpio_reset(s);
        g_assert_cmphex(qtest_readl(s, RTC_INT_ENABLE), ==, 4);
        g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 4);
        g_assert_true(qtest_get_irq(s, 0));
        /* Reproduce the stock SDK's all-causes acknowledgement. */
        qtest_writel(s, RTC_INT_CLEAR, 0xffffffff);
        g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 0);
        g_assert_false(qtest_get_irq(s, 0));
        qtest_set_irq_in(s, "/machine/soc/rtc", "event", 2, 1);
        g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 0);
        qtest_set_irq_in(s, "/machine/soc/rtc", "event", 2, 0);
        qtest_set_irq_in(s, "/machine/soc/rtc", "event", 2, 1);
        g_assert_true(qtest_get_irq(s, 0));
        qtest_writel(s, RTC_INT_ENABLE, 0);
        g_assert_false(qtest_get_irq(s, 0));
        g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 4);
        qtest_quit(s);
    }
}

static QTestState *start_rtc(void)
{
    QTestState *s = qtest_init("-machine esp8266 -serial null -serial null");

    qtest_irq_intercept_out_named(s, "/machine/soc/rtc", "sysbus-irq");
    return s;
}

static void test_rtc_counter(void)
{
    for (int boot = 0; boot < 2; boot++) {
        QTestState *s = start_rtc();

        g_assert_cmphex(qtest_readl(s, RTC_COUNTER), ==, 0);
        g_assert_cmphex(qom_uint(s, "/machine/soc/rtc/rtc-clock",
                                 "qtest-clock-period"), ==,
                        RTC_TICK_NS << 32);
        qtest_clock_step(s, RTC_TICK_NS - 1);
        g_assert_cmphex(qtest_readl(s, RTC_COUNTER), ==, 0);
        qtest_clock_step(s, 1);
        g_assert_cmphex(qtest_readl(s, RTC_COUNTER), ==, 1);
        qtest_clock_step(s, RTC_TICK_NS * 10);
        g_assert_cmphex(qtest_readl(s, RTC_COUNTER), ==, 11);
        qtest_writel(s, 0x3ff00014, 1); /* CPU160MHz cannot speed the RTC. */
        qtest_clock_step(s, RTC_TICK_NS);
        g_assert_cmphex(qtest_readl(s, RTC_COUNTER), ==, 12);
        gpio_reset(s);
        g_assert_cmphex(qtest_readl(s, RTC_COUNTER), ==, 12);
        qtest_clock_step(s, RTC_TICK_NS);
        g_assert_cmphex(qtest_readl(s, RTC_COUNTER), ==, 13);
        qtest_writel(s, RTC_COUNTER, 0xffffffff); /* Counter is readonly. */
        g_assert_cmphex(qtest_readl(s, RTC_COUNTER), ==, 13);
        qtest_writel(s, RTC_ALARM, 0xffffffff);
        gpio_reset(s);
        g_assert_cmphex(qtest_readl(s, RTC_ALARM), ==, 0xffffffff);
        /* Advance virtual time only, to one nanosecond before 32-bit wrap. */
        qtest_clock_step(s, ((1ULL << 32) - 13) * RTC_TICK_NS - 1);
        g_assert_cmphex(qtest_readl(s, RTC_COUNTER), ==, 0xffffffff);
        qtest_clock_step(s, 1);
        g_assert_cmphex(qtest_readl(s, RTC_COUNTER), ==, 0);
        g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 0);
        g_assert_false(qtest_get_irq(s, 0)); /* Alarm was never armed. */
        qtest_quit(s);
    }
}

static void test_rtc_alarm(void)
{
    QTestState *s = start_rtc();
    uint32_t now;

    /* Actual SDK pm_set_sleep_cycles writes an absolute counter target. */
    qtest_writel(s, RTC_ALARM, 1000);
    qtest_clock_step(s, 10 * RTC_TICK_NS);
    g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 0);
    qtest_writel(s, 0x60000718, 8); /* Official RTC_TIMER_TRIG_EN. */
    qtest_writel(s, 0x60000708, (1U << 20) | (1U << 21));
    qtest_writel(s, 0x3ff00014, 1);
    qtest_clock_step(s, 990 * RTC_TICK_NS - 1);
    g_assert_cmphex(qtest_readl(s, RTC_COUNTER), ==, 999);
    g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 0);
    qtest_clock_step(s, 1);
    g_assert_cmphex(qtest_readl(s, RTC_COUNTER), ==, 1000);
    g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 1);
    g_assert_cmphex(qtest_readl(s, 0x60000708), ==, 1U << 21);
    g_assert_cmphex(qtest_readl(s, 0x60000718), ==, 0x808);
    g_assert_false(qtest_get_irq(s, 0)); /* Event latched while masked. */
    qtest_writel(s, RTC_INT_ENABLE, 1);
    g_assert_true(qtest_get_irq(s, 0));
    qtest_writel(s, RTC_INT_CLEAR, 1);
    g_assert_false(qtest_get_irq(s, 0));
    /* A digital reset neither restarts RTC time nor cancels a live alarm. */
    qtest_writel(s, RTC_ALARM, 1010);
    qtest_writel(s, 0x60000708, 1U << 20);
    qtest_clock_step(s, 10 * RTC_TICK_NS - 1);
    gpio_reset(s);
    g_assert_false(qtest_get_irq(s, 0));
    qtest_clock_step(s, 1);
    g_assert_true(qtest_get_irq(s, 0));
    qtest_writel(s, RTC_INT_CLEAR, 0xffffffff);
    /* Cancelling a request prevents a later stale callback. */
    now = qtest_readl(s, RTC_COUNTER);
    qtest_writel(s, RTC_ALARM, now + 20);
    qtest_writel(s, 0x60000708, 1U << 20);
    qtest_clock_step(s, RTC_TICK_NS);
    qtest_writel(s, 0x60000708, 0);
    qtest_clock_step(s, 30 * RTC_TICK_NS);
    g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 0);
    /* Unknown sources cannot modify the timer selection. GPIO bit2 is valid. */
    qtest_writel(s, 0x60000718, 16);
    g_assert_cmphex(qtest_readl(s, 0x60000718) & 0x3f, ==, 8);
    /* Reprogramming a live request replaces its absolute deadline. */
    now = qtest_readl(s, RTC_COUNTER);
    qtest_writel(s, RTC_ALARM, now + 10);
    qtest_writel(s, 0x60000708, 1U << 20);
    qtest_clock_step(s, 5 * RTC_TICK_NS);
    now = qtest_readl(s, RTC_COUNTER);
    qtest_writel(s, RTC_ALARM, now + 30);
    qtest_clock_step(s, 30 * RTC_TICK_NS - 1);
    g_assert_false(qtest_get_irq(s, 0));
    qtest_clock_step(s, 1);
    g_assert_true(qtest_get_irq(s, 0));
    qtest_quit(s);
}

static void test_rtc_power_profiles(void)
{
    QTestState *s = start_rtc();
    QDict *response;

    /* Default remains strict; the approximation must be selected at startup. */
    qtest_writel(s, RTC_POWER_PROFILE, 0xffffffff);
    qtest_writel(s, RTC_BB_PROFILE, 4);
    g_assert_cmphex(qom_uint(s, "/machine/soc/rtc",
                            "sleep-power-profile"), ==, 0);
    g_assert_cmphex(qom_uint(s, "/machine/soc/rtc",
                            "baseband-power-profile"), ==, 0);
    qtest_quit(s);

    for (int boot = 0; boot < 2; boot++) {
        s = qtest_init("-machine esp8266,rtc-power-approx=on "
                       "-serial null -serial null");
        g_assert_cmphex(qtest_readl(s, RTC_POWER_PROFILE), ==, 0);
        g_assert_cmphex(qtest_readl(s, RTC_BB_PROFILE), ==, 0);
        qtest_writel(s, RTC_POWER_PROFILE, 0xfff);
        qtest_writel(s, RTC_BB_PROFILE, 4);
        /* Unknown profiles and inferred flag combinations are rejected. */
        qtest_writel(s, RTC_POWER_PROFILE, 1);
        qtest_writel(s, RTC_BB_PROFILE, 0x24);
        qtest_writeb(s, RTC_BB_PROFILE, 0);
        qtest_writel(s, RTC_POWER_PROFILE + 8, 0);
        g_assert_cmphex(qtest_readl(s, RTC_POWER_PROFILE), ==, 0xfff);
        g_assert_cmphex(qtest_readl(s, RTC_BB_PROFILE), ==, 4);
        gpio_reset(s);
        g_assert_cmphex(qtest_readl(s, RTC_POWER_PROFILE), ==, 0xfff);
        g_assert_cmphex(qtest_readl(s, RTC_BB_PROFILE), ==, 4);
        g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 0);
        response = qtest_qmp(s, "{ 'execute': 'qom-set', 'arguments': {"
            "'path': '/machine', 'property': 'rtc-power-approx',"
            "'value': false } }");
        g_assert_true(qdict_haskey(response, "error"));
        qobject_unref(response);
        qtest_quit(s);
    }
}

static void test_rtc_power_timed_request(void)
{
    static const uint32_t profiles[][2] = {
        { 0, 0 }, { 0, 4 }, { 0xfff, 4 }, { 0xffffffff, 0x20 },
    };
    QTestState *s = qtest_init("-machine esp8266,rtc-power-approx=on "
                               "-serial null -serial null");

    qtest_irq_intercept_out_named(s, "/machine/soc/rtc", "power-state");
    gpio_reset(s); /* Re-drive abstract always-on outputs to the interceptor. */
    for (int i = 0; i < ARRAY_SIZE(profiles); i++) {
        uint32_t now = qtest_readl(s, RTC_COUNTER);

        qtest_writel(s, RTC_INT_CLEAR, 0xffffffff);
        qtest_writel(s, RTC_POWER_PROFILE, profiles[i][0]);
        qtest_writel(s, RTC_BB_PROFILE, profiles[i][1]);
        g_assert_true(qtest_get_irq(s, 0)); /* Preparation cannot power down. */
        g_assert_true(qtest_get_irq(s, 1));
        g_assert_false(qtest_get_irq(s, 2));
        qtest_writel(s, RTC_ALARM, now + 10);
        qtest_writel(s, 0x60000718, 8);
        qtest_writel(s, 0x60000708, 1U << 20);
        g_assert_cmpint(qtest_get_irq(s, 0), ==, !profiles[i][0]);
        g_assert_cmpint(qtest_get_irq(s, 1), ==, !profiles[i][1]);
        g_assert_true(qtest_get_irq(s, 2));
        /* Profile writes while asleep prepare the next request only. */
        qtest_writel(s, RTC_POWER_PROFILE, 0);
        qtest_writel(s, RTC_BB_PROFILE, 0);
        gpio_reset(s); /* The RTC request and sampled profile are retained. */
        g_assert_cmpint(qtest_get_irq(s, 0), ==, !profiles[i][0]);
        g_assert_cmpint(qtest_get_irq(s, 1), ==, !profiles[i][1]);
        qtest_clock_step(s, 10 * RTC_TICK_NS - 1);
        g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 0);
        g_assert_true(qtest_get_irq(s, 2));
        qtest_clock_step(s, 1);
        g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 1);
        g_assert_true(qtest_get_irq(s, 0));
        g_assert_true(qtest_get_irq(s, 1));
        g_assert_false(qtest_get_irq(s, 2));
    }
    qtest_writel(s, RTC_INT_CLEAR, 0xffffffff);
    qtest_writel(s, RTC_POWER_PROFILE, 0xffffffff);
    qtest_writel(s, RTC_BB_PROFILE, 0x20);
    qtest_writel(s, RTC_ALARM, qtest_readl(s, RTC_COUNTER) + 10);
    qtest_writel(s, 0x60000708, 1U << 20);
    qtest_writel(s, 0x60000708, 0); /* Cancel restores domains without IRQ. */
    g_assert_true(qtest_get_irq(s, 0));
    g_assert_true(qtest_get_irq(s, 1));
    g_assert_false(qtest_get_irq(s, 2));
    qtest_clock_step(s, 20 * RTC_TICK_NS);
    g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 0);
    qtest_quit(s);
}

static void test_rtc_clock_profiles(void)
{
    QTestState *s = start_rtc();

    qtest_writel(s, RTC_POWER_CONTROL, 0x800000);
    qtest_writel(s, RTC_CLOCK_WAIT, 0x3203c);
    qtest_writel(s, RTC_CLOCK_POWER, 0xf0000000);
    qtest_writel(s, RTC_CLOCK_POWER, 0xfe000000);
    g_assert_cmphex(qom_uint(s, "/machine/soc/rtc",
                            "power-control-profile"), ==, 0);
    g_assert_cmphex(qom_uint(s, "/machine/soc/rtc",
                            "clock-wait-profile"), ==, 0);
    g_assert_cmphex(qom_uint(s, "/machine/soc/rtc",
                            "clock-power-profile"), ==, 0);
    qtest_quit(s);
    for (int boot = 0; boot < 2; boot++) {
        s = qtest_init("-machine esp8266,rtc-power-approx=on "
                       "-serial null -serial null");
        g_assert_cmphex(qtest_readl(s, RTC_POWER_CONTROL), ==, 0);
        g_assert_cmphex(qtest_readl(s, RTC_CLOCK_WAIT), ==, 0);
        g_assert_cmphex(qtest_readl(s, RTC_CLOCK_POWER), ==, 0);
        qtest_writel(s, RTC_POWER_CONTROL, 0x19c06a);
        qtest_writel(s, RTC_CLOCK_WAIT, 0x640c8);
        qtest_writel(s, RTC_CLOCK_POWER, 0xf0000000);
        qtest_writel(s, RTC_WAKE_PAD, 0);
        qtest_writel(s, RTC_POWER_CONTROL, 0xffffffff);
        qtest_writel(s, RTC_CLOCK_WAIT, 0x1000000);
        qtest_writel(s, RTC_CLOCK_POWER, 1);
        qtest_writel(s, RTC_WAKE_PAD, 1);
        qtest_writeb(s, RTC_CLOCK_WAIT, 0);
        gpio_reset(s);
        g_assert_cmphex(qtest_readl(s, RTC_POWER_CONTROL), ==, 0x19c06a);
        g_assert_cmphex(qtest_readl(s, RTC_CLOCK_WAIT), ==, 0x640c8);
        g_assert_cmphex(qtest_readl(s, RTC_CLOCK_POWER), ==, 0xf0000000);
        g_assert_cmphex(qtest_readl(s, RTC_WAKE_PAD), ==, 0);
        g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 0);
        qtest_writel(s, RTC_CLOCK_POWER, 0xfe000000);
        g_assert_cmphex(qtest_readl(s, RTC_CLOCK_POWER), ==, 0xfe000000);
        g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 0);
        qtest_quit(s);
    }
}

static uint32_t rtc_clock_phase(QTestState *s)
{
    return qom_uint(s, "/machine/soc/rtc", "clock-restore-phase");
}

static void test_rtc_rf_init_clock_profile(void)
{
    QTestState *s = start_rtc();
    uint32_t value;

    qtest_writel(s, RTC_CLOCK_POWER, RTC_SDK_RF_INIT_CLOCK_PROFILE);
    value = qom_uint(s, "/machine/soc/rtc", "clock-power-profile");
    g_assert_cmphex(value, ==, 0);
    qtest_quit(s);

    for (int boot = 0; boot < 2; boot++) {
        uint32_t before, after, phase;
        bool levels[3], level;

        s = qtest_init("-machine esp8266,rtc-power-approx=on "
                       "-serial null -serial null");
        qtest_irq_intercept_out_named(s, "/machine/soc/rtc", "power-state");
        gpio_reset(s);
        for (unsigned i = 0; i < ARRAY_SIZE(levels); i++) {
            levels[i] = qtest_get_irq(s, i);
        }
        value = qtest_readl(s, RTC_CLOCK_POWER);
        g_assert_cmphex(value, ==, 0);
        before = qtest_readl(s, RTC_COUNTER);

        /* Independent linked-SDK sequence; bit25 has no claimed RF meaning. */
        qtest_writel(s, RTC_CLOCK_POWER, 0xf0000000U);
        value = qtest_readl(s, RTC_CLOCK_POWER);
        value |= 1U << 25;
        g_assert_cmphex(value, ==, RTC_SDK_RF_INIT_CLOCK_PROFILE);
        qtest_writel(s, RTC_CLOCK_POWER, value);
        qtest_writel(s, RTC_CLOCK_POWER, value);
        value = qtest_readl(s, RTC_CLOCK_POWER);
        g_assert_cmphex(value, ==, RTC_SDK_RF_INIT_CLOCK_PROFILE);

        qtest_writel(s, RTC_CLOCK_POWER, RTC_SDK_RF_INIT_CLOCK_PROFILE ^ 1U);
        qtest_writel(s, RTC_CLOCK_POWER,
                     RTC_SDK_RF_INIT_CLOCK_PROFILE | (1U << 26));
        qtest_writeb(s, RTC_CLOCK_POWER, 0);
        qtest_writew(s, RTC_CLOCK_POWER, 0);
        qtest_writel(s, RTC_CLOCK_POWER + 1, RTC_SDK_RF_INIT_CLOCK_PROFILE);
        value = qtest_readl(s, RTC_CLOCK_POWER);
        g_assert_cmphex(value, ==, RTC_SDK_RF_INIT_CLOCK_PROFILE);
        after = qtest_readl(s, RTC_COUNTER);
        g_assert_cmphex(after, ==, before);
        phase = rtc_clock_phase(s);
        g_assert_cmpuint(phase, ==, 0);
        value = qtest_readl(s, RTC_INT_STATUS);
        g_assert_cmphex(value, ==, 0);

        qtest_clock_step(s, 3 * RTC_TICK_NS);
        after = qtest_readl(s, RTC_COUNTER);
        g_assert_cmpuint(after - before, ==, 3);
        for (unsigned i = 0; i < ARRAY_SIZE(levels); i++) {
            level = qtest_get_irq(s, i);
            g_assert_cmpint(level, ==, levels[i]);
        }
        gpio_reset(s);
        value = qtest_readl(s, RTC_CLOCK_POWER);
        g_assert_cmphex(value, ==, RTC_SDK_RF_INIT_CLOCK_PROFILE);
        qtest_writel(s, RTC_CLOCK_POWER, 0xfe000000U);
        value = qtest_readl(s, RTC_CLOCK_POWER);
        g_assert_cmphex(value, ==, 0xfe000000U);
        qtest_quit(s);
    }
}

static void test_rtc_clock_restore(void)
{
    QTestState *s = qtest_init("-machine esp8266,rtc-power-approx=on "
                               "-serial null -serial null");
    uint32_t now;

    qtest_irq_intercept_out_named(s, "/machine/soc/rtc", "power-state");
    gpio_reset(s);
    qtest_writel(s, RTC_POWER_CONTROL, 0x800050);
    qtest_writel(s, RTC_CLOCK_WAIT, (3U << 12) | 2);
    qtest_writel(s, RTC_CLOCK_POWER, 0xf0000000);
    qtest_writel(s, RTC_POWER_PROFILE, 0xfff);
    qtest_writel(s, RTC_BB_PROFILE, 4);
    qtest_writel(s, 0x60000718, 8);
    qtest_writel(s, RTC_ALARM, 5);
    qtest_writel(s, 0x60000708, 1U << 20);
    g_assert_cmpuint(rtc_clock_phase(s), ==, 1);
    qtest_clock_step(s, 5 * RTC_TICK_NS);
    g_assert_cmpuint(rtc_clock_phase(s), ==, 2);
    g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 0);
    g_assert_true(qtest_get_irq(s, 2));
    /* Later writes cannot shorten an already sampled restoration interval. */
    qtest_writel(s, RTC_CLOCK_WAIT, 0);
    qtest_writel(s, RTC_POWER_CONTROL, 0);
    gpio_reset(s);
    g_assert_cmpuint(rtc_clock_phase(s), ==, 2);
    qtest_writel(s, 0x3ff00014, 1); /* CPU160 cannot speed the RTC phase. */
    qtest_clock_step(s, 5 * RTC_TICK_NS - 1);
    g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 0);
    qtest_clock_step(s, 1);
    g_assert_cmpuint(rtc_clock_phase(s), ==, 0);
    g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 1);
    g_assert_false(qtest_get_irq(s, 2));
    /* Cancel during restoration must cancel its second timer as well. */
    qtest_writel(s, RTC_INT_CLEAR, 1);
    qtest_writel(s, RTC_POWER_CONTROL, 0x800000);
    qtest_writel(s, RTC_CLOCK_WAIT, (3U << 12) | 2);
    now = qtest_readl(s, RTC_COUNTER);
    qtest_writel(s, RTC_ALARM, now + 5);
    qtest_writel(s, 0x60000708, 1U << 20);
    qtest_clock_step(s, 5 * RTC_TICK_NS);
    g_assert_cmpuint(rtc_clock_phase(s), ==, 2);
    qtest_writel(s, 0x60000708, 0);
    qtest_clock_step(s, 10 * RTC_TICK_NS);
    g_assert_cmpuint(rtc_clock_phase(s), ==, 0);
    g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 0);
    /* Rearming during restoration cannot leave a stale early wake callback. */
    now = qtest_readl(s, RTC_COUNTER);
    qtest_writel(s, RTC_ALARM, now + 3);
    qtest_writel(s, 0x60000708, 1U << 20);
    qtest_clock_step(s, 3 * RTC_TICK_NS);
    g_assert_cmpuint(rtc_clock_phase(s), ==, 2);
    now = qtest_readl(s, RTC_COUNTER);
    qtest_writel(s, RTC_ALARM, now + 10);
    qtest_clock_step(s, 5 * RTC_TICK_NS);
    g_assert_cmpuint(rtc_clock_phase(s), ==, 1);
    g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 0);
    qtest_clock_step(s, 5 * RTC_TICK_NS);
    g_assert_cmpuint(rtc_clock_phase(s), ==, 2);
    qtest_clock_step(s, 5 * RTC_TICK_NS);
    g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 1);
    /* Maximum two-field count is bounded and does not truncate to 12 bits. */
    qtest_writel(s, RTC_INT_CLEAR, 1);
    qtest_writel(s, RTC_CLOCK_WAIT, 0xffffff);
    qtest_writel(s, RTC_ALARM, qtest_readl(s, RTC_COUNTER) + 1);
    qtest_writel(s, 0x60000708, 1U << 20);
    qtest_clock_step(s, RTC_TICK_NS);
    qtest_clock_step(s, 8190 * RTC_TICK_NS - 1);
    g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 0);
    qtest_clock_step(s, 1);
    g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 1);
    /* A zero control profile bypasses extra waits, not the real comparator. */
    qtest_writel(s, RTC_INT_CLEAR, 1);
    qtest_writel(s, RTC_POWER_CONTROL, 0);
    qtest_writel(s, RTC_CLOCK_WAIT, (3U << 12) | 2);
    qtest_writel(s, RTC_ALARM, qtest_readl(s, RTC_COUNTER) + 1);
    qtest_writel(s, 0x60000708, 1U << 20);
    qtest_clock_step(s, RTC_TICK_NS - 1);
    g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 0);
    qtest_clock_step(s, 1);
    g_assert_cmpuint(rtc_clock_phase(s), ==, 0);
    g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 1);
    qtest_quit(s);
}

static void test_gpio_wake_levels(void)
{
    QTestState *s = start();

    qtest_set_irq_in(s, "/machine/soc/gpio", "pin", 4, 1);
    qtest_writel(s, GPIO_PIN(4), (1U << 10) | (4U << 7));
    g_assert_cmphex(qom_uint(s, "/machine/soc/gpio", "wake-pins"), ==, 0);
    qtest_set_irq_in(s, "/machine/soc/gpio", "pin", 4, 0);
    g_assert_cmphex(qom_uint(s, "/machine/soc/gpio", "wake-pins"), ==, P4);
    /* Ack cannot deassert a held wake level. */
    qtest_writel(s, GPIO + 0x24, P4);
    g_assert_cmphex(qom_uint(s, "/machine/soc/gpio", "wake-pins"), ==, P4);
    qtest_set_irq_in(s, "/machine/soc/gpio", "pin", 5, 1);
    qtest_writel(s, GPIO_PIN(5), (1U << 10) | (5U << 7));
    g_assert_cmphex(qom_uint(s, "/machine/soc/gpio", "wake-pins"), ==,
                    P4 | P5);
    qtest_set_irq_in(s, "/machine/soc/gpio", "pin", 4, 1);
    g_assert_cmphex(qom_uint(s, "/machine/soc/gpio", "wake-pins"), ==, P5);
    qtest_writel(s, GPIO_PIN(5), 5U << 7); /* Per-pin wake enable matters. */
    qtest_writel(s, GPIO + 0x20, P4); /* Software status is not a wake level. */
    g_assert_cmphex(qom_uint(s, "/machine/soc/gpio", "wake-pins"), ==, 0);
    qtest_writel(s, GPIO_PIN(4), (1U << 10) | (1U << 7));
    qtest_set_irq_in(s, "/machine/soc/gpio", "pin", 4, 0);
    qtest_set_irq_in(s, "/machine/soc/gpio", "pin", 4, 1);
    g_assert_cmphex(qom_uint(s, "/machine/soc/gpio", "wake-pins"), ==, 0);
    gpio_reset(s);
    g_assert_cmphex(qom_uint(s, "/machine/soc/gpio", "wake-pins"), ==, 0);
    qtest_quit(s);
}

static void test_rtc_gpio_wake(void)
{
    QTestState *s = start_rtc();
    uint32_t now;

    qtest_set_irq_in(s, "/machine/soc/gpio", "pin", 4, 1);
    qtest_writel(s, GPIO_PIN(4), (1U << 10) | (4U << 7));
    qtest_writel(s, 0x60000718, 4);
    qtest_writel(s, 0x60000708, 1U << 20);
    qtest_clock_step(s, 100 * RTC_TICK_NS);
    g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 0);
    qtest_set_irq_in(s, "/machine/soc/gpio", "pin", 4, 0);
    g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 1);
    g_assert_cmphex(qtest_readl(s, 0x60000718), ==, 0x404);
    g_assert_cmphex(qtest_readl(s, 0x60000708), ==, 0);
    /* Cause latches while IRQ is masked. */
    g_assert_false(qtest_get_irq(s, 0));
    qtest_writel(s, RTC_INT_ENABLE, 1);
    g_assert_true(qtest_get_irq(s, 0));
    qtest_writel(s, RTC_INT_CLEAR, 1);
    g_assert_false(qtest_get_irq(s, 0));
    qtest_writel(s, 0x60000708, 1U << 20); /* Held level at a new request. */
    g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 1);
    qtest_writel(s, RTC_INT_CLEAR, 1);
    /* With only TIMER enabled, pad activity cannot wake the request. */
    qtest_writel(s, 0x60000718, 8);
    now = qtest_readl(s, RTC_COUNTER);
    qtest_writel(s, RTC_ALARM, now + 20);
    qtest_writel(s, 0x60000708, 1U << 20);
    qtest_set_irq_in(s, "/machine/soc/gpio", "pin", 4, 1);
    qtest_set_irq_in(s, "/machine/soc/gpio", "pin", 4, 0);
    g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 0);
    qtest_clock_step(s, 20 * RTC_TICK_NS);
    g_assert_cmphex(qtest_readl(s, 0x60000718), ==, 0x808);
    qtest_writel(s, RTC_INT_CLEAR, 1);
    /* GPIO wins before the timer, and its completion cancels that deadline. */
    qtest_set_irq_in(s, "/machine/soc/gpio", "pin", 4, 1);
    qtest_writel(s, 0x60000718, 12);
    qtest_writel(s, RTC_ALARM, qtest_readl(s, RTC_COUNTER) + 20);
    qtest_writel(s, 0x60000708, 1U << 20);
    qtest_set_irq_in(s, "/machine/soc/gpio", "pin", 4, 0);
    g_assert_cmphex(qtest_readl(s, 0x60000718), ==, 0x40c);
    qtest_writel(s, RTC_INT_CLEAR, 1);
    qtest_clock_step(s, 30 * RTC_TICK_NS);
    g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 0);
    qtest_quit(s);
}

static void test_rtc_gpio_restore(void)
{
    QTestState *s = qtest_init("-machine esp8266,rtc-power-approx=on "
                               "-serial null -serial null");

    qtest_set_irq_in(s, "/machine/soc/gpio", "pin", 4, 1);
    qtest_writel(s, GPIO_PIN(4), (1U << 10) | (4U << 7));
    qtest_writel(s, RTC_POWER_CONTROL, 0x800000);
    qtest_writel(s, RTC_CLOCK_WAIT, (2U << 12) | 1);
    qtest_writel(s, 0x60000718, 4);
    qtest_writel(s, 0x60000708, 1U << 20);
    qtest_set_irq_in(s, "/machine/soc/gpio", "pin", 4, 0);
    g_assert_cmpuint(rtc_clock_phase(s), ==, 2);
    qtest_set_irq_in(s, "/machine/soc/gpio", "pin", 4, 1);
    gpio_reset(s); /* Pad reset/deassertion cannot revoke the latched source. */
    qtest_clock_step(s, 3 * RTC_TICK_NS - 1);
    g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 0);
    qtest_clock_step(s, 1);
    g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 1);
    g_assert_cmphex(qtest_readl(s, 0x60000718), ==, 0x404);
    qtest_writel(s, RTC_INT_CLEAR, 1);
    qtest_writel(s, GPIO_PIN(4), (1U << 10) | (5U << 7));
    qtest_writel(s, 0x60000708, 1U << 20); /* GPIO4 is already high. */
    g_assert_cmpuint(rtc_clock_phase(s), ==, 2);
    qtest_writel(s, 0x60000708, 0);
    qtest_clock_step(s, 10 * RTC_TICK_NS);
    g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 0);
    g_assert_cmpuint(rtc_clock_phase(s), ==, 0);
    qtest_quit(s);
}

static void test_rtc_analog_profiles(void)
{
    static const uint32_t words[][2] = {
        { 0x60000748, 0x20302020 }, { 0x6000074c, 0x20500000 },
        { 0x60000758, 0 }, { 0x6000075c, 7 }, { 0x60000760, 7 },
        { 0x60000764, 0 }, { 0x60000780, 0 }, { 0x60000794, 0 },
        { 0x60000798, 0 }, { 0x6000079c, 0 }, { 0x600007ac, 0 },
        { 0x600007b0, 0 }, { 0x600007b4, 0 },
    };

    for (int boot = 0; boot < 2; boot++) {
        QTestState *s = qtest_init("-machine esp8266,rtc-power-approx=on "
                                   "-serial null -serial null");

        for (int i = 0; i < ARRAY_SIZE(words); i++) {
            g_assert_cmphex(qtest_readl(s, words[i][0]), ==, 0);
            qtest_writel(s, words[i][0], words[i][1]);
            qtest_writel(s, words[i][0], 0xffffffff);
            qtest_writeb(s, words[i][0], 0);
            g_assert_cmphex(qtest_readl(s, words[i][0]), ==, words[i][1]);
        }
        qtest_writel(s, 0x60000750, 0); /* Holes remain unsupported. */
        qtest_writel(s, 0x60000754, 0);
        gpio_reset(s);
        for (int i = 0; i < ARRAY_SIZE(words); i++) {
            g_assert_cmphex(qtest_readl(s, words[i][0]), ==, words[i][1]);
        }
        qtest_writel(s, RTC_POWER_CONTROL, 0x800000);
        qtest_writel(s, 0x60000718, 8);
        qtest_writel(s, RTC_ALARM, qtest_readl(s, RTC_COUNTER) + 1);
        qtest_writel(s, 0x60000708, 1U << 20);
        qtest_clock_step(s, RTC_TICK_NS);
        g_assert_cmpuint(rtc_clock_phase(s), ==, 2);
        qtest_writel(s, 0x60000748, 0); /* Snapshotted byte counts total 256. */
        qtest_writel(s, 0x6000074c, 0);
        qtest_clock_step(s, 256 * RTC_TICK_NS - 1);
        g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 0);
        qtest_clock_step(s, 1);
        g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 1);
        qtest_quit(s);
    }
}

static void test_rtc_prepared_alarm(void)
{
    for (int approximate = 0; approximate < 2; approximate++) {
        QTestState *s = qtest_initf("-machine esp8266,rtc-power-approx=%s "
                                    "-serial null -serial null",
                                    approximate ? "on" : "off");

        qtest_writel(s, RTC_ALARM, 3);
        qtest_clock_step(s, 3 * RTC_TICK_NS - 1);
        g_assert_cmpuint(qom_uint(s, "/machine/soc/rtc",
                                  "prepared-alarm-elapsed"), ==, 0);
        qtest_clock_step(s, 1);
        g_assert_cmpuint(qom_uint(s, "/machine/soc/rtc",
                                  "prepared-alarm-elapsed"), ==, approximate);
        g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 0);
        /* Reads and later time cannot turn preparation into a wake IRQ. */
        qtest_clock_step(s, 10 * RTC_TICK_NS);
        g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 0);
        gpio_reset(s); /* Our prepared event survives digital reset. */
        qtest_writel(s, 0x60000718, 8);
        qtest_writel(s, 0x60000708, 1U << 20);
        qtest_clock_step(s, 1);
        g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, approximate);
        g_assert_cmpuint(qom_uint(s, "/machine/soc/rtc",
                                  "prepared-alarm-elapsed"), ==, 0);
        qtest_quit(s);
    }
}

static void test_rtc_prepared_restore(void)
{
    QTestState *s = qtest_init("-machine esp8266,rtc-power-approx=on "
                               "-serial null -serial null");

    qtest_writel(s, RTC_POWER_CONTROL, 0x800070);
    qtest_writel(s, RTC_CLOCK_WAIT, (2U << 12) | 1);
    qtest_writel(s, RTC_ALARM, 2);
    qtest_clock_step(s, 10 * RTC_TICK_NS);
    qtest_writel(s, 0x60000718, 8);
    qtest_writel(s, 0x60000708, 1U << 20);
    qtest_clock_step(s, 0); /* Dispatch the already elapsed comparator. */
    g_assert_cmpuint(rtc_clock_phase(s), ==, 2);
    g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 0);
    qtest_clock_step(s, 3 * RTC_TICK_NS - 1);
    g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 0);
    qtest_clock_step(s, 1);
    g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 1);
    qtest_writel(s, RTC_INT_CLEAR, 1);
    qtest_writel(s, 0x60000708, 1U << 20); /* Consumed event cannot replay. */
    qtest_clock_step(s, 10 * RTC_TICK_NS);
    g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 0);
    qtest_quit(s);
}

static void test_rtc_prepared_reprogram(void)
{
    QTestState *s = qtest_init("-machine esp8266,rtc-power-approx=on "
                               "-serial null -serial null");
    uint32_t now;

    qtest_writel(s, 0x60000718, 8);
    qtest_writel(s, RTC_ALARM, 2);
    qtest_writel(s, 0x60000708, 1U << 20);
    qtest_writel(s, 0x60000708, 0); /* Explicit cancel discards preparation. */
    qtest_clock_step(s, 3 * RTC_TICK_NS);
    g_assert_cmpuint(qom_uint(s, "/machine/soc/rtc",
                              "prepared-alarm-elapsed"), ==, 0);
    now = qtest_readl(s, RTC_COUNTER);
    /* No invented expiry for past writes. */
    qtest_writel(s, RTC_ALARM, now - 1);
    qtest_clock_step(s, RTC_TICK_NS);
    g_assert_cmpuint(qom_uint(s, "/machine/soc/rtc",
                              "prepared-alarm-elapsed"), ==, 0);
    now = qtest_readl(s, RTC_COUNTER);
    qtest_writel(s, RTC_ALARM, now + 2);
    qtest_clock_step(s, 2 * RTC_TICK_NS);
    g_assert_cmpuint(qom_uint(s, "/machine/soc/rtc",
                              "prepared-alarm-elapsed"), ==, 1);
    qtest_writel(s, RTC_ALARM, qtest_readl(s, RTC_COUNTER) + 5);
    g_assert_cmpuint(qom_uint(s, "/machine/soc/rtc",
                              "prepared-alarm-elapsed"), ==, 0);
    qtest_writel(s, 0x60000708, 1U << 20);
    qtest_clock_step(s, 5 * RTC_TICK_NS - 1);
    g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 0);
    qtest_clock_step(s, 1);
    g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 1);
    qtest_writel(s, RTC_INT_CLEAR, 1);
    now = qtest_readl(s, RTC_COUNTER);
    qtest_writel(s, RTC_ALARM, now - 1);
    qtest_writel(s, 0x60000708, 1U << 20);
    qtest_clock_step(s, ((1ULL << 32) - 1) * RTC_TICK_NS - 1);
    g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 0);
    qtest_clock_step(s, 1);
    g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 1);
    qtest_quit(s);
}

static QTestState *start_dport(void)
{
    QTestState *s = qtest_init("-machine esp8266 -serial null -serial null");

    qtest_irq_intercept_out_named(s, "/machine/soc/dport", "sysbus-irq");
    return s;
}

/* Independent addresses/fields from the frozen official SDK and FIQ body. */
#define WDEV_COUNT 0x3ff20c00
#define WDEV_PENDING 0x3ff20c20
#define WDEV_ACK 0x3ff20c24
#define WDEV_TSF_LOW 0x3ff21004
#define WDEV_TSF_HIGH 0x3ff21008
#define WDEV_CONF 0x3ff21014
#define WDEV_SET_LOW 0x3ff21018
#define WDEV_SET_HIGH 0x3ff2101c
#define WDEV_TIMER_ENABLE 0x3ff21098
#define WDEV_TARGET_LOW 0x3ff2109c
#define WDEV_TARGET_HIGH 0x3ff210a0
#define WDEV_RUN (1U << 31)
#define WDEV_EVENT (1U << 27)
#define WDEV_TICK_NS 1000ULL
#define WDEV_RANDOM 0x3ff20e44 /* Independent official SDK WDEV_RAND address. */
#define WDEV_RANDOM_SAMPLES 32

static void test_wdev_counter(void)
{
    QTestState *s = start_dport();

    g_assert_cmphex(qtest_readl(s, WDEV_COUNT), ==, 0);
    g_assert_cmphex(qtest_readl(s, WDEV_TSF_LOW), ==, 0);
    qtest_clock_step(s, WDEV_TICK_NS - 1);
    g_assert_cmphex(qtest_readl(s, WDEV_COUNT), ==, 0);
    qtest_clock_step(s, 1);
    g_assert_cmphex(qtest_readl(s, WDEV_COUNT), ==, 1);
    g_assert_cmphex(qtest_readl(s, WDEV_TSF_LOW), ==, 0);
    qtest_writel(s, WDEV_CONF, WDEV_RUN);
    qtest_clock_step(s, 3 * WDEV_TICK_NS);
    g_assert_cmphex(qtest_readl(s, WDEV_TSF_LOW), ==, 3);
    qtest_writel(s, 0x3ff00014, 1); /* CPU160 does not speed the TSF clock. */
    qtest_clock_step(s, WDEV_TICK_NS);
    g_assert_cmphex(qtest_readl(s, WDEV_TSF_LOW), ==, 4);
    qtest_writel(s, WDEV_CONF, 0);
    qtest_clock_step(s, 20 * WDEV_TICK_NS);
    g_assert_cmphex(qtest_readl(s, WDEV_TSF_LOW), ==, 4);
    g_assert_cmphex(qtest_readl(s, WDEV_COUNT), ==, 25);
    /* Reproduce SDK software-reset order, then test the 64-bit rollover. */
    qtest_writel(s, WDEV_SET_LOW, 0);
    qtest_writel(s, WDEV_SET_HIGH, 0);
    qtest_writel(s, WDEV_SET_LOW, 0xfffffffe);
    qtest_writel(s, WDEV_CONF, WDEV_RUN);
    qtest_clock_step(s, 2 * WDEV_TICK_NS);
    g_assert_cmphex(qtest_readl(s, WDEV_TSF_LOW), ==, 0);
    g_assert_cmphex(qtest_readl(s, WDEV_TSF_HIGH), ==, 1);
    g_assert_cmphex(qtest_readl(s, WDEV_SET_LOW), ==, 0xfffffffe);
    gpio_reset(s);
    g_assert_cmphex(qtest_readl(s, WDEV_COUNT), ==, 0);
    g_assert_cmphex(qtest_readl(s, WDEV_CONF), ==, 0);
    g_assert_cmphex(qtest_readl(s, WDEV_TSF_LOW), ==, 0);
    g_assert_cmphex(qtest_readl(s, WDEV_TSF_HIGH), ==, 0);
    qtest_clock_step(s, ((1ULL << 32) + 7) * WDEV_TICK_NS);
    g_assert_cmphex(qtest_readl(s, WDEV_COUNT), ==, 7);
    g_assert_cmphex(qtest_readl(s, WDEV_TSF_LOW), ==, 0);
    qtest_quit(s);
}

static void test_wdev_timer_irq(void)
{
    QTestState *s = start_dport();

    qtest_writel(s, WDEV_CONF, WDEV_RUN);
    qtest_writel(s, WDEV_TARGET_LOW, 10);
    qtest_writel(s, WDEV_TIMER_ENABLE, WDEV_RUN);
    qtest_clock_step(s, 10 * WDEV_TICK_NS - 1);
    g_assert_cmphex(qtest_readl(s, WDEV_PENDING), ==, 0);
    qtest_clock_step(s, 1);
    g_assert_cmphex(qtest_readl(s, WDEV_PENDING), ==, WDEV_EVENT);
    g_assert_false(qtest_get_irq(s, 0));
    qtest_writel(s, 0x3ff20c18, WDEV_EVENT);
    g_assert_false(qtest_get_irq(s, 0));
    qtest_writel(s, 0x3ff00000, 1);
    g_assert_true(qtest_get_irq(s, 0));
    qtest_writel(s, 0x3ff00000, 0);
    g_assert_false(qtest_get_irq(s, 0));
    qtest_writel(s, 0x3ff00000, 1);
    g_assert_true(qtest_get_irq(s, 0));
    qtest_writel(s, WDEV_ACK, 1U << 26); /* Another cause cannot ack TSF0. */
    g_assert_true(qtest_get_irq(s, 0));
    qtest_writel(s, WDEV_TIMER_ENABLE, 0); /* Disable is not an acknowledge. */
    g_assert_true(qtest_get_irq(s, 0));
    qtest_writel(s, WDEV_ACK, WDEV_EVENT);
    g_assert_false(qtest_get_irq(s, 0));
    qtest_clock_step(s, 100 * WDEV_TICK_NS);
    g_assert_cmphex(qtest_readl(s, WDEV_PENDING), ==, 0);
    qtest_writel(s, WDEV_SET_LOW, 0);
    qtest_writel(s, WDEV_TARGET_LOW, 4);
    qtest_writel(s, WDEV_TIMER_ENABLE, WDEV_RUN);
    qtest_clock_step(s, 4 * WDEV_TICK_NS);
    g_assert_true(qtest_get_irq(s, 0));
    qtest_writel(s, WDEV_ACK, 0xffffffff);
    g_assert_false(qtest_get_irq(s, 0));
    qtest_clock_step(s, 100 * WDEV_TICK_NS); /* One-shot, no ack replay. */
    g_assert_cmphex(qtest_readl(s, WDEV_PENDING), ==, 0);
    gpio_reset(s);
    qtest_writel(s, 0x3ff00000, 1);
    qtest_writel(s, 0x3ff20c18, WDEV_EVENT);
    g_assert_false(qtest_get_irq(s, 0));
    qtest_quit(s);
}

static void test_wdev_timer_reprogram(void)
{
    QTestState *s = start_dport();

    qtest_writel(s, WDEV_CONF, WDEV_RUN);
    qtest_writel(s, WDEV_TARGET_LOW, 10);
    qtest_writel(s, WDEV_TIMER_ENABLE, WDEV_RUN);
    qtest_clock_step(s, 4 * WDEV_TICK_NS);
    qtest_writel(s, WDEV_TARGET_LOW, 20);
    qtest_clock_step(s, 6 * WDEV_TICK_NS);
    g_assert_cmphex(qtest_readl(s, WDEV_PENDING), ==, 0);
    qtest_clock_step(s, 10 * WDEV_TICK_NS);
    g_assert_cmphex(qtest_readl(s, WDEV_PENDING), ==, WDEV_EVENT);
    qtest_writel(s, WDEV_ACK, WDEV_EVENT);
    qtest_writel(s, WDEV_TIMER_ENABLE, 0);
    qtest_writel(s, WDEV_SET_LOW, 0);
    qtest_writel(s, WDEV_TARGET_LOW, 10);
    qtest_writel(s, WDEV_TIMER_ENABLE, WDEV_RUN);
    qtest_clock_step(s, 5 * WDEV_TICK_NS);
    qtest_writel(s, WDEV_CONF, 0);
    qtest_clock_step(s, 20 * WDEV_TICK_NS);
    g_assert_cmphex(qtest_readl(s, WDEV_PENDING), ==, 0);
    qtest_writel(s, WDEV_CONF, WDEV_RUN);
    qtest_clock_step(s, 5 * WDEV_TICK_NS - 1);
    g_assert_cmphex(qtest_readl(s, WDEV_PENDING), ==, 0);
    qtest_clock_step(s, 1);
    g_assert_cmphex(qtest_readl(s, WDEV_PENDING), ==, WDEV_EVENT);
    qtest_writel(s, WDEV_ACK, WDEV_EVENT);
    qtest_writel(s, WDEV_TARGET_LOW, 30);
    qtest_writel(s, WDEV_TIMER_ENABLE, 0);
    qtest_clock_step(s, 40 * WDEV_TICK_NS); /* No stale cancelled expiry. */
    g_assert_cmphex(qtest_readl(s, WDEV_PENDING), ==, 0);
    /* Past 64-bit target waits for wrap. */
    qtest_writel(s, WDEV_TARGET_LOW, 1);
    qtest_writel(s, WDEV_TIMER_ENABLE, WDEV_RUN);
    qtest_clock_step(s, 1000 * WDEV_TICK_NS);
    g_assert_cmphex(qtest_readl(s, WDEV_PENDING), ==, 0);
    gpio_reset(s);
    qtest_clock_step(s, 1000 * WDEV_TICK_NS);
    g_assert_cmphex(qtest_readl(s, WDEV_PENDING), ==, 0);
    qtest_quit(s);
}

static void test_wdev_timer_wrap_access(void)
{
    QTestState *s = start_dport();

    qtest_writel(s, WDEV_SET_LOW, 0xfffffffe);
    qtest_writel(s, WDEV_SET_HIGH, 0);
    qtest_writel(s, WDEV_TARGET_LOW, 1);
    qtest_writel(s, WDEV_TARGET_HIGH, 1);
    qtest_writel(s, WDEV_CONF, WDEV_RUN);
    qtest_writel(s, WDEV_TIMER_ENABLE, WDEV_RUN);
    qtest_clock_step(s, 3 * WDEV_TICK_NS - 1);
    g_assert_cmphex(qtest_readl(s, WDEV_PENDING), ==, 0);
    qtest_clock_step(s, 1);
    g_assert_cmphex(qtest_readl(s, WDEV_TSF_HIGH), ==, 1);
    g_assert_cmphex(qtest_readl(s, WDEV_TSF_LOW), ==, 1);
    g_assert_cmphex(qtest_readl(s, WDEV_PENDING), ==, WDEV_EVENT);
    qtest_writel(s, WDEV_CONF, WDEV_RUN | 8);
    qtest_writeb(s, WDEV_CONF, 0);
    qtest_writel(s, WDEV_TIMER_ENABLE, WDEV_RUN | 1);
    qtest_writew(s, WDEV_TIMER_ENABLE, 0);
    g_assert_cmphex(qtest_readl(s, WDEV_CONF), ==, WDEV_RUN);
    g_assert_cmphex(qtest_readl(s, WDEV_TIMER_ENABLE), ==, WDEV_RUN);
    qtest_writel(s, WDEV_PENDING, 0);
    qtest_writeb(s, WDEV_ACK, 0xff);
    g_assert_cmphex(qtest_readl(s, WDEV_PENDING), ==, WDEV_EVENT);
    qtest_writel(s, WDEV_TSF_LOW, 0xffffffff); /* Readonly counter. */
    qtest_writel(s, WDEV_COUNT, 0xffffffff);
    qtest_writel(s, 0x3ff20c84, 0xffffffff); /* No transmit engine. */
    qtest_writel(s, 0x3ff21000, 0); /* Nearby holes remain unsupported. */
    g_assert_cmphex(qtest_readl(s, 0x3ff20c84), ==, 0);
    g_assert_cmphex(qtest_readl(s, WDEV_TSF_LOW), ==, 1);
    g_assert_cmphex(qtest_readl(s, WDEV_COUNT), ==, 3);
    qtest_quit(s);
}

static void test_wdev_random(void)
{
    uint32_t reference[WDEV_RANDOM_SAMPLES];
    uint32_t observed[WDEV_RANDOM_SAMPLES];
    uint32_t different = 0;
    uint32_t value;
    bool irq;
    QTestState *s;

    /* Explicit test-only seed; ordinary station runs keep default entropy. */
    s = qtest_init("-machine esp8266 -serial null -serial null -seed 0x8266");
    for (unsigned i = 0; i < WDEV_RANDOM_SAMPLES; i++) {
        reference[i] = qtest_readl(s, WDEV_RANDOM);
        different |= reference[i] ^ reference[0];
    }
    qtest_quit(s);
    g_assert_cmphex(different, !=, 0); /* Reject a constant register stub. */

    s = qtest_init("-machine esp8266 -serial null -serial null -seed 0x8266");
    qtest_irq_intercept_out_named(s, "/machine/soc/wdev-timer", "sysbus-irq");
    qtest_writel(s, WDEV_CONF, WDEV_RUN);
    qtest_writel(s, WDEV_TARGET_LOW, 10);
    qtest_writel(s, WDEV_TIMER_ENABLE, WDEV_RUN);
    for (unsigned i = 0; i < WDEV_RANDOM_SAMPLES / 2; i++) {
        qtest_writel(s, WDEV_RANDOM, ~reference[i]); /* Read-only device. */
        observed[i] = qtest_readl(s, WDEV_RANDOM);
    }
    value = qtest_readl(s, WDEV_COUNT);
    g_assert_cmphex(value, ==, 0);
    value = qtest_readl(s, WDEV_PENDING);
    g_assert_cmphex(value, ==, 0);
    irq = qtest_get_irq(s, 0);
    g_assert_false(irq);
    qtest_clock_step(s, 10 * WDEV_TICK_NS);
    value = qtest_readl(s, WDEV_PENDING);
    g_assert_cmphex(value, ==, WDEV_EVENT);
    irq = qtest_get_irq(s, 0);
    g_assert_true(irq);

    /* Digital reset clears the timer, without reseeding guest entropy. */
    qtest_qmp_assert_success(s, "{ 'execute': 'system_reset' }");
    for (unsigned i = WDEV_RANDOM_SAMPLES / 2; i < WDEV_RANDOM_SAMPLES; i++) {
        observed[i] = qtest_readl(s, WDEV_RANDOM);
    }
    value = qtest_readl(s, WDEV_COUNT);
    g_assert_cmphex(value, ==, 0);
    value = qtest_readl(s, WDEV_PENDING);
    g_assert_cmphex(value, ==, 0);
    irq = qtest_get_irq(s, 0);
    g_assert_false(irq);
    qtest_quit(s);
    g_assert_cmpmem(reference, sizeof(reference), observed, sizeof(observed));
}

static void test_rtc_gpio16(void)
{
    static const uint32_t invalid[] = { 2, 0x20, 0x40, 0xffffffff };
    QTestState *s = qtest_init("-machine esp8266 -serial null -serial null");

    qtest_irq_intercept_out_named(s, "/machine/soc/rtc", "gpio16-drive");
    g_assert_cmphex(qtest_readl(s, RTC_GPIO_OUT), ==, 0);
    g_assert_cmphex(qtest_readl(s, RTC_GPIO_ENABLE), ==, 0);
    g_assert_cmphex(qtest_readl(s, RTC_GPIO_PAD), ==, 0);
    qtest_set_irq_in(s, "/machine/soc/rtc", "gpio16-input", 0, 1);
    /* Exact official gpio_output_enable selection: (pad & ~0x43) | 1. */
    qtest_writel(s, RTC_GPIO_PAD, 1);
    qtest_writel(s, RTC_GPIO_CONF, 0);
    g_assert_cmphex(qtest_readl(s, RTC_GPIO_INPUT), ==, 1);
    qtest_writel(s, RTC_GPIO_OUT, 1);
    g_assert_true(qtest_get_irq(s, 0));
    g_assert_false(qtest_get_irq(s, 1));
    qtest_set_irq_in(s, "/machine/soc/rtc", "gpio16-input", 0, 0);
    g_assert_cmphex(qtest_readl(s, RTC_GPIO_INPUT), ==, 0);
    qtest_writel(s, RTC_GPIO_ENABLE, 1);
    g_assert_true(qtest_get_irq(s, 1));
    g_assert_cmphex(qtest_readl(s, RTC_GPIO_INPUT), ==, 1);
    qtest_writel(s, RTC_GPIO_OUT, 0);
    g_assert_false(qtest_get_irq(s, 0));
    qtest_set_irq_in(s, "/machine/soc/rtc", "gpio16-input", 0, 1);
    g_assert_cmphex(qtest_readl(s, RTC_GPIO_INPUT), ==, 0);
    qtest_writel(s, RTC_GPIO_ENABLE, 0);
    g_assert_false(qtest_get_irq(s, 1));
    g_assert_cmphex(qtest_readl(s, RTC_GPIO_INPUT), ==, 1);
    qtest_writel(s, RTC_GPIO_PAD, 9); /* Official rtc_pin.pulldown bit3. */
    qtest_set_irq_in(s, "/machine/soc/rtc", "gpio16-input", 0, -1);
    g_assert_cmphex(qtest_readl(s, RTC_GPIO_INPUT), ==, 0);
    for (int i = 0; i < ARRAY_SIZE(invalid); i++) {
        qtest_writel(s, RTC_GPIO_PAD, invalid[i]);
        g_assert_cmphex(qtest_readl(s, RTC_GPIO_PAD), ==, 9);
    }
    qtest_writel(s, RTC_GPIO_OUT, 2);
    qtest_writel(s, RTC_GPIO_ENABLE, 2);
    /* Conservative readonly input policy. */
    qtest_writel(s, RTC_GPIO_INPUT, 1);
    qtest_writel(s, RTC_GPIO_CONF, 1); /* Automatic routing is unqualified. */
    qtest_writel(s, 0x60000780, 1); /* No broad storage for nearby RTC words. */
    g_assert_cmphex(qtest_readl(s, RTC_GPIO_OUT), ==, 0);
    g_assert_cmphex(qtest_readl(s, RTC_GPIO_ENABLE), ==, 0);
    g_assert_cmphex(qtest_readl(s, RTC_GPIO_INPUT), ==, 0);
    g_assert_cmphex(qtest_readl(s, RTC_GPIO_CONF), ==, 0);
    g_assert_cmphex(qtest_readl(s, RTC_INT_STATUS), ==, 0);
    g_assert_cmphex(qtest_readl(s, GPIO + 0x1c), ==, 0);
    qtest_writel(s, RTC_GPIO_PAD, 0);
    qtest_writel(s, RTC_GPIO_ENABLE, 1);
    g_assert_false(qtest_get_irq(s, 1)); /* Mux must select the GPIO first. */
    qtest_writel(s, RTC_GPIO_PAD, 1);
    qtest_writel(s, RTC_GPIO_OUT, 1);
    qtest_writel(s, GPIO, 0x1234);
    gpio_reset(s);
    g_assert_cmphex(qtest_readl(s, GPIO), ==, 0);
    g_assert_cmphex(qtest_readl(s, RTC_GPIO_PAD), ==, 1);
    g_assert_cmphex(qtest_readl(s, RTC_GPIO_OUT), ==, 1);
    g_assert_cmphex(qtest_readl(s, RTC_GPIO_ENABLE), ==, 1);
    g_assert_cmphex(qtest_readl(s, RTC_GPIO_INPUT), ==, 1);
    g_assert_true(qtest_get_irq(s, 0));
    g_assert_true(qtest_get_irq(s, 1));
    qtest_quit(s);
    /* A fresh powered instance does not inherit this state. */
    s = qtest_init("-machine esp8266 -serial null -serial null");
    g_assert_cmphex(qtest_readl(s, RTC_GPIO_OUT), ==, 0);
    g_assert_cmphex(qtest_readl(s, RTC_GPIO_ENABLE), ==, 0);
    g_assert_cmphex(qtest_readl(s, RTC_GPIO_PAD), ==, 0);
    qtest_quit(s);
}

static void test_dport_nmi(void)
{
    for (int boot = 0; boot < 2; boot++) {
        QTestState *s = start_dport();

        g_assert_cmphex(qtest_readl(s, 0x3ff00000), ==, 0);
        g_assert_cmphex(qtest_readl(s, 0x3ff20c18), ==, 0);
        qtest_set_irq_in(s, "/machine/soc/dport", "wdev", 27, 1);
        qtest_writel(s, 0x3ff00000, 1);
        g_assert_false(qtest_get_irq(s, 0));
        qtest_writel(s, 0x3ff20c18, 1U << 27);
        g_assert_true(qtest_get_irq(s, 0));
        qtest_writel(s, 0x3ff00000, 0);
        g_assert_false(qtest_get_irq(s, 0));
        qtest_writel(s, 0x3ff00000, 2); /* Unsupported fields do not unmask. */
        g_assert_cmphex(qtest_readl(s, 0x3ff00000), ==, 0);
        g_assert_false(qtest_get_irq(s, 0));
        qtest_writel(s, 0x3ff00000, 1);
        qtest_writel(s, 0x3ff20c18, 0);
        g_assert_false(qtest_get_irq(s, 0));
        qtest_writel(s, 0x3ff20c18, 1U << 27);
        g_assert_true(qtest_get_irq(s, 0));
        gpio_reset(s);
        g_assert_cmphex(qtest_readl(s, 0x3ff00000), ==, 0);
        g_assert_cmphex(qtest_readl(s, 0x3ff20c18), ==, 0);
        g_assert_false(qtest_get_irq(s, 0));
        /* A controller reset does not change its external event pin. */
        qtest_writel(s, 0x3ff00000, 1);
        qtest_writel(s, 0x3ff20c18, 1U << 27);
        g_assert_true(qtest_get_irq(s, 0));
        qtest_set_irq_in(s, "/machine/soc/dport", "wdev", 27, 0);
        g_assert_false(qtest_get_irq(s, 0));
        qtest_quit(s);
    }
}

static void test_dport_edge(void)
{
    QTestState *s = start_dport();

    qtest_set_irq_in(s, "/machine/soc/dport", "edge", 0, 1);
    g_assert_false(qtest_get_irq(s, 1));
    qtest_writel(s, 0x3ff00004, 3);
    g_assert_true(qtest_get_irq(s, 1));
    g_assert_false(qtest_get_irq(s, 2));
    qtest_set_irq_in(s, "/machine/soc/dport", "edge", 1, 1);
    g_assert_true(qtest_get_irq(s, 2));
    qtest_writel(s, 0x3ff00004, 2);
    g_assert_false(qtest_get_irq(s, 1));
    g_assert_true(qtest_get_irq(s, 2));
    qtest_writel(s, 0x3ff00004, 4);
    g_assert_cmphex(qtest_readl(s, 0x3ff00004), ==, 2);
    g_assert_true(qtest_get_irq(s, 2));
    qtest_set_irq_in(s, "/machine/soc/dport", "edge", 1, 0);
    g_assert_false(qtest_get_irq(s, 2));
    gpio_reset(s);
    g_assert_cmphex(qtest_readl(s, 0x3ff00004), ==, 0);
    g_assert_false(qtest_get_irq(s, 0));
    g_assert_false(qtest_get_irq(s, 1));
    g_assert_false(qtest_get_irq(s, 2));
    qtest_quit(s);
}

static void test_dport_clock(void)
{
    QTestState *s = start_dport();
    const char *clocks[] = {
        "/machine/soc/dport/cpu-clock", "/machine/soc/cpu0/clk-in",
    };

    for (int mode = 0; mode < 2; mode++) {
        qtest_writel(s, 0x3ff00014, mode);
        g_assert_cmphex(qtest_readl(s, 0x3ff00014), ==, mode);
        for (int i = 0; i < ARRAY_SIZE(clocks); i++) {
            g_assert_cmphex(qom_uint(s, clocks[i], "qtest-clock-period"), ==,
                            mode ? 26843545600ULL : 53687091200ULL);
        }
    }
    qtest_writel(s, 0x3ff00014, 2);
    g_assert_cmphex(qtest_readl(s, 0x3ff00014), ==, 1);
    gpio_reset(s);
    g_assert_cmphex(qtest_readl(s, 0x3ff00014), ==, 0);
    for (int i = 0; i < ARRAY_SIZE(clocks); i++) {
        g_assert_cmphex(qom_uint(s, clocks[i], "qtest-clock-period"), ==,
                        53687091200ULL);
    }
    qtest_quit(s);
}

static void test_wdt_feed_gate(void)
{
    QTestState *s = start_dport();

    g_assert_cmphex(qtest_readl(s, WDT), ==, 0);
    qtest_writel(s, WDT + 4, 0);
    qtest_writel(s, WDT + 8, 1);
    qtest_writel(s, WDT, 0x39); /* SDK mode0, reset length7, enable. */
    qtest_writel(s, WDT + 0x14, 0x73);
    qtest_writel(s, WDT + 4, 5); /* Live period changes are unqualified. */
    qtest_writel(s, WDT + 8, 16);
    qtest_writel(s, WDT, 0x3b); /* Unknown response mode cannot mutate state. */
    qtest_writel(s, WDT, 0x79);
    g_assert_cmphex(qtest_readl(s, WDT), ==, 0x39);
    g_assert_cmphex(qtest_readl(s, WDT + 4), ==, 0);
    g_assert_cmphex(qtest_readl(s, WDT + 8), ==, 1);
    qtest_clock_step(s, WDT_UNIT_NS - 1);
    qtest_writel(s, 0x3ff00014, 1); /* CPU160MHz does not speed the WDT. */
    g_assert_false(qtest_get_irq(s, 1));
    qtest_clock_step(s, 1);
    g_assert_false(qtest_get_irq(s, 1)); /* Source fired while gate was off. */
    qtest_writel(s, 0x3ff00004, 1);
    g_assert_true(qtest_get_irq(s, 1));
    qtest_writel(s, WDT + 0x14, 0x72);
    g_assert_true(qtest_get_irq(s, 1));
    qtest_writel(s, WDT + 0x14, 0x73);
    g_assert_false(qtest_get_irq(s, 1));
    qtest_clock_step(s, WDT_UNIT_NS - 1);
    qtest_writel(s, WDT, 0x39); /* Same EN value is not a feed. */
    qtest_clock_step(s, 1);
    g_assert_true(qtest_get_irq(s, 1));
    qtest_clock_step(s, WDT_UNIT_NS); /* Feed during the second interval. */
    qtest_writel(s, WDT + 0x14, 0x73);
    g_assert_false(qtest_get_irq(s, 1));
    qtest_writel(s, WDT, 0x38);
    qtest_clock_step(s, 100 * WDT_UNIT_NS);
    g_assert_false(qtest_get_irq(s, 1));
    /* SDK04 parameter15 must not overflow or depend on CPU frequency. */
    qtest_writel(s, WDT + 4, 15);
    qtest_writel(s, WDT + 8, 11);
    qtest_writel(s, WDT, 0x39);
    qtest_clock_step(s, (1ULL << 15) * WDT_UNIT_NS - 1);
    g_assert_false(qtest_get_irq(s, 1));
    qtest_clock_step(s, 1);
    g_assert_true(qtest_get_irq(s, 1));
    qtest_writel(s, WDT, 0x38);
    g_assert_false(qtest_get_irq(s, 1));
    qtest_clock_step(s, (1ULL << 11) * WDT_UNIT_NS);
    qtest_quit(s);
}

static void test_dport_restart_registers(void)
{
    QTestState *s = start_dport();

    g_assert_cmphex(qtest_readl(s, DPORT_PERIPHERAL_CONTROL), ==, 0);
    qtest_writel(s, DPORT_PERIPHERAL_CONTROL, DPORT_WDT_CLOCK_GATED);
    /* Unknown domains require opt-in. */
    qtest_writel(s, DPORT_PERIPHERAL_CONTROL,
                 DPORT_SDK_RESTART_PULSE | DPORT_WDT_CLOCK_GATED);
    qtest_writeb(s, DPORT_PERIPHERAL_CONTROL, 0);
    g_assert_cmphex(qtest_readl(s, DPORT_PERIPHERAL_CONTROL),
                   ==, DPORT_WDT_CLOCK_GATED);
    qtest_writel(s, DPORT_UART_PIN_SWAP, UART0_PIN_SWAP);
    /* Only the SDK UART0 swap bit is modeled. */
    qtest_writel(s, DPORT_UART_PIN_SWAP, 8);
    g_assert_cmphex(qtest_readl(s, DPORT_UART_PIN_SWAP), ==, UART0_PIN_SWAP);
    gpio_reset(s);
    g_assert_cmphex(qtest_readl(s, DPORT_PERIPHERAL_CONTROL), ==, 0);
    g_assert_cmphex(qtest_readl(s, DPORT_UART_PIN_SWAP), ==, 0);
    qtest_quit(s);

    s = qtest_init("-machine esp8266,rtc-power-approx=on "
                    "-serial null -serial null");
    qtest_writel(s, 0x60000730, 0x12345678);
    qtest_writel(s, 0x3ff00014, 1);
    qtest_clock_step(s, 1000);
    /* Exact bound SDK sequence; no manufactured CPU/peripheral reset. */
    qtest_writel(s, DPORT_PERIPHERAL_CONTROL, DPORT_SDK_RESTART_PROFILE);
    qtest_writel(s, DPORT_PERIPHERAL_CONTROL,
                 qtest_readl(s, DPORT_PERIPHERAL_CONTROL) |
                 DPORT_SDK_RESTART_PULSE);
    g_assert_cmphex(qtest_readl(s, DPORT_PERIPHERAL_CONTROL), ==,
                   DPORT_SDK_RESTART_PROFILE | DPORT_SDK_RESTART_PULSE);
    qtest_writel(s, DPORT_PERIPHERAL_CONTROL,
                 qtest_readl(s, DPORT_PERIPHERAL_CONTROL) &
                 ~DPORT_SDK_RESTART_PULSE);
    g_assert_cmphex(qtest_readl(s, DPORT_PERIPHERAL_CONTROL),
                   ==, DPORT_SDK_RESTART_PROFILE);
    g_assert_cmphex(qtest_readl(s, 0x3ff00014), ==, 1);
    g_assert_cmphex(qtest_readl(s, WDEV_COUNT), ==, 1);
    g_assert_cmphex(qtest_readl(s, 0x60000730), ==, 0x12345678);
    gpio_reset(s);
    g_assert_cmphex(qtest_readl(s, DPORT_PERIPHERAL_CONTROL), ==, 0);
    qtest_quit(s);
}

static void test_wdt_clock_gate(void)
{
    QTestState *s = start_dport();

    qtest_writel(s, WDT + 4, 2);
    qtest_writel(s, WDT + 8, 1);
    qtest_writel(s, 0x3ff00004, 1);
    qtest_writel(s, WDT, 0x39);
    qtest_clock_step(s, 2 * WDT_UNIT_NS);
    qtest_writel(s, DPORT_PERIPHERAL_CONTROL, DPORT_WDT_CLOCK_GATED);
    qtest_clock_step(s, 100 * WDT_UNIT_NS);
    /* Same level must not reload the timer. */
    qtest_writel(s, DPORT_PERIPHERAL_CONTROL, DPORT_WDT_CLOCK_GATED);
    g_assert_false(qtest_get_irq(s, 1));
    g_assert_cmphex(qtest_readl(s, WDT), ==, 0x39);
    qtest_writel(s, DPORT_PERIPHERAL_CONTROL, 0);
    qtest_clock_step(s, 2 * WDT_UNIT_NS - 1);
    g_assert_false(qtest_get_irq(s, 1));
    qtest_clock_step(s, 1);
    g_assert_true(qtest_get_irq(s, 1));
    qtest_clock_step(s, WDT_UNIT_NS);
    qtest_writel(s, DPORT_PERIPHERAL_CONTROL, DPORT_WDT_CLOCK_GATED);
    qtest_clock_step(s, 100 * WDT_UNIT_NS);
    /* A clock gate does not clear the IRQ. */
    g_assert_true(qtest_get_irq(s, 1));
    g_assert_cmphex(qtest_readl(s, 0x60000714), ==, 1);
    qtest_writel(s, DPORT_PERIPHERAL_CONTROL, 0);
    qtest_clock_step(s, WDT_UNIT_NS - 1);
    g_assert_cmphex(qtest_readl(s, WDT), ==, 0x39);
    qtest_clock_step(s, 1);
    qtest_qmp_eventwait(s, "WATCHDOG");
    qtest_qmp_eventwait(s, "RESET");
    g_assert_cmphex(qtest_readl(s, 0x60000714), ==, 4);
    g_assert_cmphex(qtest_readl(s, WDT), ==, 0);
    g_assert_cmphex(qtest_readl(s, DPORT_PERIPHERAL_CONTROL), ==, 0);
    qtest_quit(s);
}

static void test_wdt_gated_feed_disable(void)
{
    QTestState *s = start_dport();

    qtest_writel(s, WDT + 4, 2);
    qtest_writel(s, WDT + 8, 1);
    qtest_writel(s, 0x3ff00004, 1);
    qtest_writel(s, WDT, 0x39);
    qtest_clock_step(s, WDT_UNIT_NS);
    qtest_writel(s, DPORT_PERIPHERAL_CONTROL, DPORT_WDT_CLOCK_GATED);
    qtest_writel(s, WDT + 0x14, 0x73);
    qtest_clock_step(s, 100 * WDT_UNIT_NS);
    g_assert_false(qtest_get_irq(s, 1));
    qtest_writel(s, DPORT_PERIPHERAL_CONTROL, 0);
    qtest_clock_step(s, 4 * WDT_UNIT_NS - 1);
    g_assert_false(qtest_get_irq(s, 1));
    qtest_clock_step(s, 1);
    g_assert_true(qtest_get_irq(s, 1));
    qtest_writel(s, DPORT_PERIPHERAL_CONTROL, DPORT_WDT_CLOCK_GATED);
    qtest_writel(s, WDT, 0x38);
    qtest_writel(s, WDT + 0x14, 0x73);
    qtest_writel(s, DPORT_PERIPHERAL_CONTROL, 0);
    qtest_clock_step(s, 100 * WDT_UNIT_NS);
    g_assert_false(qtest_get_irq(s, 1));
    g_assert_cmphex(qtest_readl(s, WDT), ==, 0x38);
    qtest_writel(s, DPORT_PERIPHERAL_CONTROL, DPORT_WDT_CLOCK_GATED);
    qtest_writel(s, WDT, 0x39);
    gpio_reset(s); /* Reset releases the gate and leaves the WDT disabled. */
    qtest_clock_step(s, 100 * WDT_UNIT_NS);
    g_assert_cmphex(qtest_readl(s, DPORT_PERIPHERAL_CONTROL), ==, 0);
    g_assert_cmphex(qtest_readl(s, WDT), ==, 0);
    qtest_quit(s);
}

static void test_wdt_reset_retention(void)
{
    QTestState *s = start_dport();

    /* Standard QEMU watchdog policy must be honored without a false cause. */
    qtest_qmp_assert_success(s, "{'execute':'watchdog-set-action',"
                              "'arguments':{'action':'none'}}");
    qtest_writel(s, WDT + 4, 1);
    qtest_writel(s, WDT + 8, 0);
    qtest_writel(s, WDT, 0x39);
    qtest_clock_step(s, 3 * WDT_UNIT_NS);
    qtest_qmp_eventwait(s, "WATCHDOG");
    g_assert_cmphex(qtest_readl(s, WDT), ==, 0x39);
    g_assert_cmphex(qtest_readl(s, 0x60000714), ==, 1);
    qtest_quit(s);
    /* WATCHDOG is rate-limited; a fresh VM preserves RESET event ordering. */
    s = start_dport();
    qtest_writel(s, WDT + 4, 1);
    qtest_writel(s, WDT + 8, 0);
    qtest_writel(s, 0x60000730, 0x12345678);
    qtest_writel(s, RTC_GPIO_PAD, 1);
    qtest_writel(s, RTC_GPIO_OUT, 1);
    qtest_writel(s, RTC_GPIO_ENABLE, 1);
    qtest_writel(s, 0x3ff00004, 1);
    qtest_writel(s, WDT, 0x39);
    qtest_clock_step(s, 2 * WDT_UNIT_NS);
    g_assert_true(qtest_get_irq(s, 1));
    qtest_clock_step(s, WDT_UNIT_NS - 1);
    g_assert_cmphex(qtest_readl(s, 0x60000714), ==, 1);
    qtest_clock_step(s, 1);
    qtest_qmp_eventwait(s, "WATCHDOG");
    qtest_qmp_eventwait(s, "RESET");
    g_assert_cmphex(qtest_readl(s, 0x60000714), ==, 4);
    g_assert_cmphex(qtest_readl(s, 0x60000730), ==, 0x12345678);
    g_assert_cmphex(qtest_readl(s, RTC_GPIO_INPUT), ==, 1);
    g_assert_cmphex(qtest_readl(s, RTC_GPIO_ENABLE), ==, 1);
    g_assert_cmpuint(qtest_readl(s, RTC_COUNTER), >, 0);
    g_assert_cmphex(qtest_readl(s, WDT), ==, 0);
    g_assert_cmphex(qtest_readl(s, WDT + 4), ==, 0);
    g_assert_cmphex(qtest_readl(s, WDT + 8), ==, 0);
    g_assert_cmphex(qtest_readl(s, 0x3ff00004), ==, 0);
    g_assert_false(qtest_get_irq(s, 1));
    gpio_reset(s); /* Software/digital reset retains the hardware cause. */
    g_assert_cmphex(qtest_readl(s, 0x60000714), ==, 4);
    qtest_clock_step(s, 100 * WDT_UNIT_NS);
    g_assert_cmphex(qtest_readl(s, WDT), ==, 0);
    qtest_quit(s);
}

static QTestState *start_spi_image_mode(char **filename, uint8_t **image,
                                       bool writable)
{
    GError *error = NULL;
    int fd = g_file_open_tmp("esp8266-spi-XXXXXX", filename, &error);

    g_assert_no_error(error);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    *image = g_malloc(2 * MIB);
    for (unsigned i = 0; i < 2 * MIB; i++) {
        (*image)[i] = i ^ (i >> 8) ^ (i >> 16) ^ 0x5a;
    }
    g_assert_true(g_file_set_contents(*filename, (char *)*image,
                                     2 * MIB, &error));
    g_assert_no_error(error);
    return qtest_initf("-machine esp8266%s -serial null -serial null "
                       "-drive \"if=mtd,format=raw,%sfile=%s\"",
                       writable ? ",flash-writable=on" : "",
                       writable ? "" : "readonly=on,", *filename);
}

static QTestState *start_spi_image(char **filename, uint8_t **image)
{
    return start_spi_image_mode(filename, image, false);
}

static void check_spi_image_file(const char *filename, const uint8_t *image)
{
    g_autofree char *contents = NULL;
    gsize size;
    GError *error = NULL;

    g_assert_true(g_file_get_contents(filename, &contents, &size, &error));
    g_assert_no_error(error);
    g_assert_cmpuint(size, ==, 2 * MIB);
    g_assert_cmpmem(contents, size, image, 2 * MIB);
    unlink(filename);
}

static void test_cache_flush(void)
{
    g_autofree char *filename = NULL;
    g_autofree uint8_t *image = NULL;
    QTestState *s = start_spi_image(&filename, &image);
    uint32_t control;

    g_assert_cmphex(qtest_readl(s, CACHE_CTRL), ==, 0);
    /* A guest cannot create a completion without requesting the operation. */
    qtest_writel(s, CACHE_CTRL, CACHE_FLUSH_DONE);
    g_assert_cmphex(qtest_readl(s, CACHE_CTRL), ==, 0);
    qtest_writel(s, CACHE_CTRL, CACHE_ENABLE | CACHE_HIGH | CACHE_FLUSH);
    control = qtest_readl(s, CACHE_CTRL);
    g_assert_cmphex(control, ==, CACHE_ENABLE | CACHE_HIGH | CACHE_FLUSH |
                    CACHE_FLUSH_DONE);
    g_assert_cmphex(qtest_readl(s, CACHE_BASE), ==, ldl_le_p(image + MIB));
    /* The ROM clears the request using a readback that includes completion. */
    qtest_writel(s, CACHE_CTRL, control & ~CACHE_FLUSH);
    g_assert_cmphex(qtest_readl(s, CACHE_CTRL), ==, CACHE_ENABLE | CACHE_HIGH);
    g_assert_cmphex(qtest_readl(s, CACHE_BASE), ==, ldl_le_p(image + MIB));
    qtest_writel(s, CACHE_CTRL, CACHE_FLUSH);
    g_assert_cmphex(qtest_readl(s, CACHE_CTRL), ==,
                    CACHE_FLUSH | CACHE_FLUSH_DONE);
    qtest_writel(s, CACHE_CTRL, 0);
    g_assert_cmphex(qtest_readl(s, CACHE_CTRL), ==, 0);
    qtest_writel(s, CACHE_CTRL, CACHE_ENABLE | CACHE_FLUSH);
    qtest_qmp_assert_success(s, "{ 'execute': 'system_reset' }");
    qtest_qmp_eventwait(s, "RESET");
    g_assert_cmphex(qtest_readl(s, CACHE_CTRL), ==, 0);
    qtest_writel(s, CACHE_CTRL, CACHE_ENABLE);
    g_assert_cmphex(qtest_readl(s, CACHE_BASE), ==, ldl_le_p(image));
    qtest_quit(s);
    check_spi_image_file(filename, image);
}

static void test_cache_allocation(void)
{
    const uint32_t allocation = 0x3ff00024;
    const uint32_t base[2] = { 0x40108000, 0x4010c000 };
    const uint32_t mask[2] = { 1U << 4, 1U << 3 };
    const uint32_t full_cache = 1U << 26;
    g_autofree char *filename = NULL;
    g_autofree uint8_t *image = NULL;
    QTestState *s = start_spi_image(&filename, &image);

    g_assert_cmphex(qtest_readl(s, allocation), ==, 0x18);
    qtest_writel(s, allocation, 0);
    for (int i = 0; i < 2; i++) {
        g_assert_cmphex(qtest_readl(s, base[i]), ==, 0);
        qtest_writel(s, base[i], 0x826600a0 + i);
        qtest_writel(s, base[i] + 0x3ffc, 0x826600e0 + i);
    }
    qtest_writel(s, 0x40100000, 0x826600f0);
    for (int i = 0; i < 2; i++) {
        qtest_writel(s, allocation, mask[i]);
        g_assert_cmphex(qtest_readl(s, base[i]), !=, 0x826600a0 + i);
        qtest_writel(s, base[i], 0xdeadbeef);
        g_assert_cmphex(qtest_readl(s, base[1 - i]), ==, 0x826600a1 - i);
        qtest_writel(s, allocation, 0);
        g_assert_cmphex(qtest_readl(s, base[i]), ==, 0x826600a0 + i);
        g_assert_cmphex(qtest_readl(s, base[i] + 0x3ffc), ==, 0x826600e0 + i);
    }
    /* ROM v=0: 16 KiB cache, with the lower extra bank available as IRAM. */
    qtest_writel(s, allocation, 8);
    qtest_writel(s, CACHE_CTRL, CACHE_ENABLE);
    g_assert_cmphex(qtest_readl(s, base[0]), ==, 0x826600a0);
    g_assert_cmphex(qtest_readl(s, base[1]), !=, 0x826600a1);
    g_assert_cmphex(qtest_readl(s, CACHE_BASE), ==, ldl_le_p(image));
    /* ROM v=1: 32 KiB cache and both extra banks removed from IRAM. */
    qtest_writel(s, allocation, 0x18);
    qtest_writel(s, CACHE_CTRL, CACHE_ENABLE | full_cache);
    g_assert_cmphex(qtest_readl(s, CACHE_CTRL), ==, CACHE_ENABLE | full_cache);
    for (int i = 0; i < 2; i++) {
        g_assert_cmphex(qtest_readl(s, base[i]), !=, 0x826600a0 + i);
    }
    g_assert_cmphex(qtest_readl(s, CACHE_BASE), ==, ldl_le_p(image));
    qtest_writel(s, allocation, 0x19); /* Unknown fields cannot change banks. */
    g_assert_cmphex(qtest_readl(s, allocation), ==, 0x18);
    gpio_reset(s);
    g_assert_cmphex(qtest_readl(s, allocation), ==, 0x18);
    g_assert_cmphex(qtest_readl(s, CACHE_CTRL), ==, 0);
    qtest_writel(s, allocation, 0);
    g_assert_cmphex(qtest_readl(s, 0x40100000), ==, 0x826600f0);
    for (int i = 0; i < 2; i++) {
        g_assert_cmphex(qtest_readl(s, base[i]), ==, 0x826600a0 + i);
        g_assert_cmphex(qtest_readl(s, base[i] + 0x3ffc), ==, 0x826600e0 + i);
    }
    qtest_quit(s);
    check_spi_image_file(filename, image);
}

static void test_spi_flash(void)
{
    g_autofree char *filename = NULL;
    g_autofree uint8_t *image = NULL;
    QTestState *s = start_spi_image(&filename, &image);

    qtest_irq_intercept_out_named(s, "/machine/soc/spi0", "sysbus-irq");
    g_assert_cmphex(qtest_readl(s, SPI0), ==, 0);
    g_assert_cmphex(qtest_readl(s, SPI0 + 8), ==, 1U << 13);
    qtest_writel(s, SPI0, 1U << 28); /* Existing w25q16 JEDEC ID. */
    g_assert_cmphex(qtest_readl(s, SPI0 + SPI_W0) & 0xffffff, ==, 0x1540ef);
    g_assert_true(qtest_get_irq(s, 0));
    g_assert_cmphex(qtest_readl(s, SPI0 + SPI_SLAVE), ==,
                    (1U << 23) | SPI_ENABLE | SPI_DONE);
    qtest_writel(s, SPI0 + SPI_SLAVE, 0);
    g_assert_false(qtest_get_irq(s, 0));
    qtest_writel(s, SPI0, 1U << 30); /* WREN and actual flash WEL status. */
    qtest_writel(s, SPI0, 1U << 27);
    g_assert_cmphex(qtest_readl(s, SPI0 + 0x10) & 3, ==, 2);
    qtest_writel(s, SPI0, 1U << 29); /* WRDI */
    qtest_writel(s, SPI0, 1U << 27);
    g_assert_cmphex(qtest_readl(s, SPI0 + 0x10) & 3, ==, 0);
    qtest_writel(s, SPI0 + 4, (64U << 24) | 0x1234);
    qtest_writel(s, SPI0, 1U << 31); /* Default fast-read, one dummy byte. */
    for (int i = 0; i < 16; i++) {
        g_assert_cmphex(qtest_readl(s, SPI0 + SPI_W0 + i * 4), ==,
                        ldl_le_p(image + 0x1234 + i * 4));
    }
    qtest_writel(s, CACHE_CTRL, CACHE_ENABLE);
    g_assert_cmphex(qtest_readl(s, CACHE_BASE + 0x1234), ==,
                    ldl_le_p(image + 0x1234));
    qtest_writel(s, SPI1 + 4, 0xabcdef);
    g_assert_cmphex(qtest_readl(s, SPI0 + 4), ==, (64U << 24) | 0x1234);
    qtest_writel(s, SPI1, 1U << 28); /* No peripheral is wired to SPI1. */
    g_assert_cmphex(qtest_readl(s, SPI1 + SPI_W0), ==, 0);
    gpio_reset(s);
    g_assert_cmphex(qtest_readl(s, SPI0 + SPI_SLAVE), ==, SPI_ENABLE);
    g_assert_cmphex(qtest_readl(s, SPI0 + 4), ==, 0);
    g_assert_cmphex(qtest_readl(s, SPI1 + 4), ==, 0);
    g_assert_false(qtest_get_irq(s, 0));
    qtest_writel(s, SPI0 + 4, (4U << 24) | 0x1234);
    qtest_writel(s, SPI0, 1U << 31);
    g_assert_cmphex(qtest_readl(s, SPI0 + SPI_W0), ==,
                    ldl_le_p(image + 0x1234));
    qtest_quit(s);
    check_spi_image_file(filename, image);
}

static void test_spi_readonly_user(void)
{
    g_autofree char *filename = NULL;
    g_autofree uint8_t *image = NULL;
    QTestState *s = start_spi_image(&filename, &image);
    uint32_t before;

    qtest_writel(s, SPI0 + 0x1c, (1U << 31) | (1U << 30) | (1U << 28));
    qtest_writel(s, SPI0 + 0x20, (23U << 26) | (31U << 8));
    qtest_writel(s, SPI0 + 0x24, (7U << 28) | 0x03);
    qtest_writel(s, SPI0 + 4, 0x1234 << 8); /* USER address is MSB-aligned. */
    qtest_writel(s, SPI0, 1U << 18);
    g_assert_cmphex(qtest_readl(s, SPI0 + SPI_W0), ==,
                    ldl_le_p(image + 0x1234));
    qtest_writel(s, SPI0 + 0x1c,
                  (1U << 31) | (1U << 30) | (1U << 28) | (1U << 24));
    qtest_writel(s, SPI0 + SPI_W0, 0x12345678);
    qtest_writel(s, SPI0, 1U << 18);
    g_assert_cmphex(qtest_readl(s, SPI0 + SPI_W0), ==, 0x12345678);
    g_assert_cmphex(qtest_readl(s, SPI0 + SPI_W0 + 32), ==,
                    ldl_le_p(image + 0x1234));

    /* A WREN frame may not smuggle a second command in its MOSI bytes. */
    qtest_writel(s, SPI0 + 0x1c, (1U << 31) | (1U << 27));
    qtest_writel(s, SPI0 + 0x20, 63U << 17);
    qtest_writel(s, SPI0 + 0x24, (7U << 28) | 0x06);
    qtest_writel(s, SPI0 + SPI_W0, 0x00123402);
    before = qtest_readl(s, SPI0 + SPI_SLAVE);
    qtest_writel(s, SPI0, 1U << 18);
    g_assert_cmphex(qtest_readl(s, SPI0 + SPI_SLAVE), ==, before);
    qtest_writel(s, SPI0, 1U << 27);
    g_assert_cmphex(qtest_readl(s, SPI0 + 0x10) & 2, ==, 0);
    qtest_writel(s, SPI0, 1U << 30);
    before = qtest_readl(s, SPI0 + SPI_SLAVE);
    for (int bit = 22; bit <= 25; bit++) { /* CE/BE/SE/PP */
        qtest_writel(s, SPI0, 1U << bit);
        g_assert_cmphex(qtest_readl(s, SPI0 + SPI_SLAVE), ==, before);
    }
    qtest_writel(s, SPI0 + 0x1c, (1U << 31) | (1U << 30) | (1U << 27));
    qtest_writel(s, SPI0 + 0x20, (23U << 26) | (31U << 17));
    qtest_writel(s, SPI0 + 0x24, (7U << 28) | 0x02);
    qtest_writel(s, SPI0, 1U << 18);
    g_assert_cmphex(qtest_readl(s, SPI0 + SPI_SLAVE), ==, before);
    qtest_writel(s, SPI0 + 4, 65U << 24);
    qtest_writel(s, SPI0, 1U << 31);
    g_assert_cmphex(qtest_readl(s, SPI0 + SPI_SLAVE), ==, before);
    qtest_writel(s, SPI0 + 4, (4U << 24) | 0x1234);
    qtest_writel(s, SPI0, 1U << 31);
    g_assert_cmphex(qtest_readl(s, SPI0 + SPI_W0), ==,
                    ldl_le_p(image + 0x1234));
    qtest_writel(s, CACHE_CTRL, CACHE_ENABLE);
    g_assert_cmphex(qtest_readl(s, CACHE_BASE + 0x1234), ==,
                    ldl_le_p(image + 0x1234));
    qtest_quit(s);
    check_spi_image_file(filename, image);
}

static void check_spi_bytes(QTestState *s, const uint8_t *image, uint32_t addr)
{
    qtest_writel(s, SPI0 + 8, 0);
    qtest_writel(s, SPI0 + 4, (64U << 24) | addr);
    qtest_writel(s, SPI0, 1U << 31);
    for (unsigned i = 0; i < 16; i++) {
        /* ldl_le_p() returns int in this QEMU revision; retain all 32 bits. */
        g_assert_cmphex(qtest_readl(s, SPI0 + SPI_W0 + i * 4), ==,
                        (uint32_t)ldl_le_p(image + addr + i * 4));
    }
}

static void test_spi_writable_dedicated(void)
{
    g_autofree char *filename = NULL;
    g_autofree uint8_t *image = NULL;
    QTestState *s = start_spi_image_mode(&filename, &image, true);
    uint32_t old, before;

    qtest_writel(s, CACHE_CTRL, CACHE_ENABLE | CACHE_2M);
    old = qtest_readl(s, CACHE_BASE + 0x9f00);
    /* CPU stores to the window cannot program the NOR array. */
    qtest_writel(s, CACHE_BASE + 0x9f00, 0xdeadbeef);
    g_assert_cmphex(qtest_readl(s, CACHE_BASE + 0x9f00), ==, old);
    qtest_writel(s, SPI0 + 4, 0x9abc);
    qtest_writel(s, SPI0, 1U << 24); /* Erase without WEL has no effect. */
    check_spi_bytes(s, image, 0x9fc0);
    qtest_writel(s, SPI0, 1U << 30);
    qtest_writel(s, SPI0 + 4, 0x9abc);
    qtest_writel(s, SPI0, 1U << 24); /* NOR aligns to its containing sector. */
    memset(image + 0x9000, 0xff, 0x1000);
    check_spi_bytes(s, image, 0x9fc0);
    g_assert_cmphex(qtest_readl(s, CACHE_BASE + 0x9f00), ==, old);
    qtest_writel(s, CACHE_CTRL, CACHE_ENABLE | CACHE_2M | CACHE_FLUSH);
    g_assert_true(qtest_readl(s, CACHE_CTRL) & CACHE_FLUSH_DONE);
    g_assert_cmphex(qtest_readl(s, CACHE_BASE + 0x9f00), ==, 0xffffffff);

    /* Page Program wraps columns within one real NOR page, up to 64 bytes. */
    for (unsigned i = 0; i < 16; i++) {
        uint8_t data[4] = { 0x80 + i * 4, 0x81 + i * 4,
                            0x82 + i * 4, 0x83 + i * 4 };
        qtest_writel(s, SPI0 + SPI_W0 + i * 4, ldl_le_p(data));
    }
    qtest_writel(s, SPI0 + 4, (64U << 24) | 0x9ff0);
    qtest_writel(s, SPI0, 1U << 30);
    qtest_writel(s, SPI0, 1U << 25);
    for (unsigned i = 0; i < 64; i++) {
        image[0x9f00 + ((0xf0 + i) & 255)] &= 0x80 + i;
    }
    check_spi_bytes(s, image, 0x9f00);
    check_spi_bytes(s, image, 0x9ff0); /* Next sector was not programmed. */
    qtest_writel(s, SPI0, 1U << 27);
    g_assert_cmphex(qtest_readl(s, SPI0 + 0x10) & 2, ==, 0);
    for (unsigned i = 0; i < 16; i++) {
        qtest_writel(s, SPI0 + SPI_W0 + i * 4, 0);
    }
    qtest_writel(s, SPI0 + 4, (64U << 24) | 0x9ff0);
    qtest_writel(s, SPI0, 1U << 25); /* Previous PP consumed WEL. */
    check_spi_bytes(s, image, 0x9f00);
    for (unsigned i = 0; i < 16; i++) {
        qtest_writel(s, SPI0 + SPI_W0 + i * 4, 0xffffffff);
    }
    qtest_writel(s, SPI0 + 4, (64U << 24) | 0x9ff0);
    qtest_writel(s, SPI0, 1U << 30);
    qtest_writel(s, SPI0, 1U << 25); /* NOR cannot program zero bits to one. */
    check_spi_bytes(s, image, 0x9f00);
    qtest_writel(s, SPI0, 1U << 30);
    before = qtest_readl(s, SPI0 + SPI_SLAVE);
    for (unsigned count = 0; count <= 65; count += 65) {
        qtest_writel(s, SPI0 + 4, (count << 24) | 0x9ff0);
        qtest_writel(s, SPI0, 1U << 25);
        g_assert_cmphex(qtest_readl(s, SPI0 + SPI_SLAVE), ==, before);
    }
    qtest_writel(s, SPI0, 1U << 27);
    g_assert_cmphex(qtest_readl(s, SPI0 + 0x10) & 2, ==, 2);
    /* Re-enable without a flush request also refreshes the CPU mapping. */
    qtest_writel(s, CACHE_CTRL, 0);
    qtest_writel(s, CACHE_CTRL, CACHE_ENABLE | CACHE_2M);
    g_assert_cmphex(qtest_readl(s, CACHE_BASE + 0x9f00), ==,
                    (uint32_t)ldl_le_p(image + 0x9f00));
    qtest_writel(s, SPI0 + 4, 0x11111);
    qtest_writel(s, SPI0, 1U << 23);
    memset(image + 0x10000, 0xff, 0x10000);
    check_spi_bytes(s, image, 0xffc0);
    check_spi_bytes(s, image, 0x10000);
    gpio_reset(s);
    qtest_writel(s, CACHE_CTRL, CACHE_ENABLE | CACHE_2M);
    g_assert_cmphex(qtest_readl(s, CACHE_BASE + 0x9f00), ==,
                    (uint32_t)ldl_le_p(image + 0x9f00));
    g_assert_cmphex(qtest_readl(s, CACHE_BASE + 0x10000), ==, 0xffffffff);
    qtest_quit(s);
    check_spi_image_file(filename, image);
}

static void spi_user_frame(QTestState *s, uint8_t opcode, bool addr,
                            uint32_t address, unsigned bytes)
{
    qtest_writel(s, SPI0 + 0x1c, (1U << 31) | (addr ? 1U << 30 : 0) |
                  (bytes ? 1U << 27 : 0));
    qtest_writel(s, SPI0 + 0x20, (addr ? 23U << 26 : 0) |
                  (bytes ? (bytes * 8 - 1) << 17 : 0));
    qtest_writel(s, SPI0 + 0x24, (7U << 28) | opcode);
    qtest_writel(s, SPI0 + 4, address << 8);
    qtest_writel(s, SPI0, 1U << 18);
}

static void test_spi_writable_user(void)
{
    g_autofree char *filename = NULL;
    g_autofree uint8_t *image = NULL;
    QTestState *s = start_spi_image_mode(&filename, &image, true);
    uint32_t before;

    qtest_writel(s, SPI0 + 8, 0);
    before = qtest_readl(s, SPI0 + SPI_SLAVE);
    spi_user_frame(s, 0x06, false, 0, 1); /* Reject an extra-command payload. */
    g_assert_cmphex(qtest_readl(s, SPI0 + SPI_SLAVE), ==, before);
    spi_user_frame(s, 0x06, false, 0, 0);
    before = qtest_readl(s, SPI0 + SPI_SLAVE);
    spi_user_frame(s, 0x20, true, 0x12345, 1); /* Erase has no MOSI data. */
    g_assert_cmphex(qtest_readl(s, SPI0 + SPI_SLAVE), ==, before);
    spi_user_frame(s, 0x20, true, 0x12345, 0);
    memset(image + 0x12000, 0xff, 0x1000);
    check_spi_bytes(s, image, 0x12fc0);
    for (unsigned i = 0; i < 16; i++) {
        qtest_writel(s, SPI0 + SPI_W0 + i * 4, 0x11223344 + i);
        stl_le_p(image + 0x12fc0 + i * 4, 0x11223344 + i);
    }
    spi_user_frame(s, 0x06, false, 0, 0);
    spi_user_frame(s, 0x02, true, 0x12fc0, 64);
    check_spi_bytes(s, image, 0x12fc0);
    spi_user_frame(s, 0x06, false, 0, 0);
    before = qtest_readl(s, SPI0 + SPI_SLAVE);
    spi_user_frame(s, 0x02, false, 0x12fc0, 4); /* Address is mandatory. */
    g_assert_cmphex(qtest_readl(s, SPI0 + SPI_SLAVE), ==, before);
    spi_user_frame(s, 0xc7, true, 0, 0); /* Chip erase has no address phase. */
    g_assert_cmphex(qtest_readl(s, SPI0 + SPI_SLAVE), ==, before);
    check_spi_bytes(s, image, 0x12fc0);
    spi_user_frame(s, 0xc7, false, 0, 0);
    memset(image, 0xff, 2 * MIB);
    qtest_writel(s, CACHE_CTRL, CACHE_ENABLE | CACHE_2M | CACHE_FLUSH);
    g_assert_cmphex(qtest_readl(s, CACHE_BASE + 0x12fc0), ==, 0xffffffff);
    check_spi_bytes(s, image, 0);
    check_spi_bytes(s, image, 0x1fffc0);
    qtest_quit(s);
    check_spi_image_file(filename, image);
}

static void test_spi_shared_irq(void)
{
    QTestState *s = qtest_init("-machine esp8266 -serial null -serial null");

    qtest_irq_intercept_out(s, "/machine/soc/spi-irq");
    qtest_writel(s, SPI0 + SPI_SLAVE, SPI_ENABLE | SPI_DONE);
    qtest_writel(s, SPI1 + SPI_SLAVE, SPI_ENABLE | SPI_DONE);
    g_assert_true(qtest_get_irq(s, 0));
    qtest_writel(s, SPI0 + SPI_SLAVE, 0);
    g_assert_true(qtest_get_irq(s, 0));
    qtest_writel(s, SPI1 + SPI_SLAVE, 0);
    g_assert_false(qtest_get_irq(s, 0));
    qtest_writel(s, SPI1 + SPI_SLAVE, SPI_ENABLE | SPI_DONE);
    gpio_reset(s);
    g_assert_false(qtest_get_irq(s, 0));
    qtest_quit(s);
}

static void test_sar_observed_clear(void)
{
    for (int enabled = 0; enabled < 2; enabled++) {
        QTestState *s = qtest_initf("-machine esp8266,rom-zero-clear=%s "
                                    "-serial null -serial null",
                                    enabled ? "on" : "off");

        g_assert_cmpuint(qom_uint(s, "/machine/soc/sar", "observed-clears"),
                          ==, 0);
        qtest_writel(s, 0x60000d48, 0);
        g_assert_cmpuint(qom_uint(s, "/machine/soc/sar", "observed-clears"),
                          ==, enabled);
        qtest_writel(s, 0x60000d48, 1);
        g_assert_cmpuint(qom_uint(s, "/machine/soc/sar", "observed-clears"),
                          ==, enabled);
        gpio_reset(s);
        g_assert_cmpuint(qom_uint(s, "/machine/soc/sar", "observed-clears"),
                          ==, 0);
        qtest_quit(s);
    }
}

#define ANALOG_WRITE (1U << 24)
#define ANALOG_BUSY (1U << 25)
#define ANALOG_NS 1000ULL /* Explicit model policy, not a measured bus rate. */
#define ANALOG0 0x60000d00
#define ANALOG1 0x60000d04
#define ANALOG2 0x60000d08
#define ANALOG4 0x60000d10
#define ANALOG_HOST1_BLOCK 0x62U
#define ANALOG_SDM_BLOCK 0x63U
#define ANALOG_SDM_BEGIN 7U
#define ANALOG_SDM_END 23U

static QTestState *start_analog(void)
{
    return qtest_init("-machine esp8266,rtc-power-approx=on "
                      "-serial null -serial null");
}

static void test_sar_clock_approx(void)
{
    QTestState *s = start();

    qtest_writel(s, 0x60000d40, 8);
    qtest_writel(s, ANALOG4, ANALOG_WRITE | 0x880167);
    qtest_clock_step(s, 2 * ANALOG_NS);
    g_assert_cmphex(qom_uint(s, "/machine/soc/sar", "clock-profile"), ==, 0);
    g_assert_cmpuint(qom_uint(s, "/machine/soc/sar", "i2c-completions"), ==, 0);
    qtest_quit(s);

    s = start_analog();
    g_assert_cmphex(qtest_readl(s, 0x60000d40), ==, 0);
    qtest_writel(s, 0x60000d40, 8);
    g_assert_cmphex(qtest_readl(s, 0x60000d40), ==, 8);
    qtest_writel(s, 0x60000d40, 12);
    qtest_writeb(s, 0x60000d40, 0);
    g_assert_cmphex(qtest_readl(s, 0x60000d40), ==, 8);
    /* Approximation does not implicitly admit the separate ROM-zero option. */
    qtest_writel(s, 0x60000d48, 0);
    g_assert_cmpuint(qom_uint(s, "/machine/soc/sar", "observed-clears"), ==, 0);
    gpio_reset(s);
    g_assert_cmphex(qtest_readl(s, 0x60000d40), ==, 0);
    qtest_quit(s);
}

static void test_sar_bbpll_restart_profile(void)
{
    QTestState *s = start();

    qtest_writel(s, SAR_CLOCK_PROFILE, SAR_SDK_BBPLL_END);
    g_assert_cmphex(qom_uint(s, "/machine/soc/sar", "clock-profile"), ==, 0);
    qtest_quit(s);

    s = start_analog();
    qtest_writel(s, 0x60000730, 0x12345678);
    /* Exact SDK bbpll_cal(1) profile order; latch only, not a PLL model. */
    qtest_writel(s, SAR_CLOCK_PROFILE, SAR_SDK_BBPLL_BEGIN);
    qtest_clock_step(s, 1000000);
    qtest_writel(s, SAR_CLOCK_PROFILE, SAR_SDK_BBPLL_END);
    g_assert_cmphex(qtest_readl(s, SAR_CLOCK_PROFILE), ==, SAR_SDK_BBPLL_END);
    qtest_writel(s, SAR_CLOCK_PROFILE, 12);
    qtest_writel(s, SAR_CLOCK_PROFILE, 1);
    qtest_writeb(s, SAR_CLOCK_PROFILE, 0);
    qtest_clock_step(s, 1000);
    g_assert_cmphex(qtest_readl(s, SAR_CLOCK_PROFILE), ==, SAR_SDK_BBPLL_END);
    g_assert_cmphex(qtest_readl(s, 0x3ff00014), ==, 0);
    g_assert_cmphex(qtest_readl(s, 0x60000730), ==, 0x12345678);
    g_assert_cmpuint(qom_uint(s, "/machine/soc/sar", "i2c-completions"), ==, 0);
    gpio_reset(s);
    g_assert_cmphex(qtest_readl(s, SAR_CLOCK_PROFILE), ==, 0);
    qtest_quit(s);
}

static void test_sar_restart_pulse(void)
{
    for (int flags = 0; flags < 4; flags++) {
        QTestState *s = qtest_initf("-machine esp8266,rom-zero-clear=%s,"
            "rtc-power-approx=%s -serial null -serial null",
            flags & 1 ? "on" : "off", flags & 2 ? "on" : "off");

        qtest_writel(s, 0x60000d48, 2);
        g_assert_cmphex(qtest_readl(s, 0x60000d48), ==, flags == 3 ? 2 : 0);
        /* Bits outside the two reviewed SDK pulse shapes remain unsupported. */
        qtest_writel(s, SAR_SDK_CONTROL, SAR_UNSUPPORTED_CONTROL_BIT);
        qtest_writeb(s, 0x60000d48, 0);
        g_assert_cmphex(qtest_readl(s, 0x60000d48), ==, flags == 3 ? 2 : 0);
        g_assert_cmpuint(qom_uint(s, "/machine/soc/sar", "observed-clears"),
                          ==, 0);
        qtest_writel(s, 0x60000d48, 0);
        g_assert_cmphex(qtest_readl(s, 0x60000d48), ==, 0);
        g_assert_cmpuint(qom_uint(s, "/machine/soc/sar", "observed-clears"),
                          ==, !!(flags & 1));
        qtest_writel(s, 0x60000d48, 2);
        gpio_reset(s);
        g_assert_cmphex(qtest_readl(s, 0x60000d48), ==, 0);
        qtest_quit(s);
    }
}

static void check_sar_control(QTestState *s, uint32_t expected)
{
    uint32_t value = qtest_readl(s, SAR_SDK_CONTROL);

    g_assert_cmphex(value, ==, expected);
}

static void test_sar_bb_evm_pulse(void)
{
    for (int flags = 0; flags < 4; flags++) {
        QTestState *s = qtest_initf("-machine esp8266,rom-zero-clear=%s,"
            "rtc-power-approx=%s -serial null -serial null",
            flags & 1 ? "on" : "off", flags & 2 ? "on" : "off");
        uint32_t expected = flags == 3 ? SAR_SDK_BB_EVM_PULSE : 0;
        uint32_t word;

        qtest_writel(s, RTC_PULSE_RESET_GUARD, PULSE_RESET_GUARD_VALUE);
        /* Actual SDK read/OR/write then read/AND/write sequence. */
        word = qtest_readl(s, SAR_SDK_CONTROL);
        qtest_writel(s, SAR_SDK_CONTROL, word | SAR_SDK_BB_EVM_PULSE);
        check_sar_control(s, expected);
        word = qtest_readl(s, SAR_SDK_CONTROL);
        qtest_writel(s, SAR_SDK_CONTROL, word & ~SAR_SDK_BB_EVM_PULSE);
        check_sar_control(s, 0);

        qtest_writel(s, SAR_SDK_CONTROL, SAR_SDK_RESTART_PULSE);
        word = qtest_readl(s, SAR_SDK_CONTROL);
        qtest_writel(s, SAR_SDK_CONTROL, word | SAR_SDK_BB_EVM_PULSE);
        expected = flags == 3 ?
                   SAR_SDK_BB_EVM_PULSE | SAR_SDK_RESTART_PULSE : 0;
        check_sar_control(s, expected);
        word = qtest_readl(s, SAR_SDK_CONTROL);
        qtest_writel(s, SAR_SDK_CONTROL, word & ~SAR_SDK_BB_EVM_PULSE);
        expected = flags == 3 ? SAR_SDK_RESTART_PULSE : 0;
        check_sar_control(s, expected);

        qtest_writel(s, SAR_SDK_CONTROL,
                     SAR_UNSUPPORTED_CONTROL_BIT | expected);
        qtest_writel(s, SAR_SDK_CONTROL, 0x80000000U | expected);
        qtest_writeb(s, SAR_SDK_CONTROL, 0);
        qtest_writew(s, SAR_SDK_CONTROL, 0);
        check_sar_control(s, expected);
        word = qtest_readl(s, 0x3ff00014);
        g_assert_cmphex(word, ==, 0);
        word = qtest_readl(s, RTC_PULSE_RESET_GUARD);
        g_assert_cmphex(word, ==, PULSE_RESET_GUARD_VALUE);
        word = qom_uint(s, "/machine/soc/sar", "i2c-completions");
        g_assert_cmpuint(word, ==, 0);
        gpio_reset(s);
        check_sar_control(s, 0);
        qtest_quit(s);
    }
}

static uint32_t analog_read_byte(QTestState *s, uint32_t host, uint32_t select)
{
    qtest_writel(s, host, select);
    g_assert_cmphex(qtest_readl(s, host), ==, select | ANALOG_BUSY);
    qtest_clock_step(s, ANALOG_NS);
    return (qtest_readl(s, host) >> 16) & 0xff;
}

static void test_sar_i2c_transfer(void)
{
    static const uint32_t pairs[][2] = {
        { ANALOG0, 0x0f77 }, { ANALOG0, 0x1877 }, { ANALOG0, 0x1c77 },
        { ANALOG2, 0x086a }, { ANALOG4, 0x0167 }, { ANALOG4, 0x0267 },
        { ANALOG4, 0x0467 },
    };
    QTestState *s = start_analog();
    uint32_t masked;

    for (int i = 0; i < ARRAY_SIZE(pairs); i++) {
        uint32_t data = 0xa0 + i;
        uint32_t command = ANALOG_WRITE | (data << 16) | pairs[i][1];

        g_assert_cmphex(analog_read_byte(s, pairs[i][0], pairs[i][1]), ==, 0);
        qtest_writel(s, pairs[i][0], command);
        qtest_clock_step(s, ANALOG_NS - 1);
        g_assert_cmphex(qtest_readl(s, pairs[i][0]), ==, command | ANALOG_BUSY);
        qtest_clock_step(s, 1);
        g_assert_cmphex(qtest_readl(s, pairs[i][0]), ==, command);
        g_assert_cmphex(analog_read_byte(s, pairs[i][0], pairs[i][1]),
                        ==, data);
    }
    /* Actual ROM masked-write packing must preserve bits outside the field. */
    masked = analog_read_byte(s, ANALOG4, 0x0467);
    masked = (masked & ~0x1fU) | 19;
    qtest_writel(s, ANALOG4, ANALOG_WRITE | (masked << 16) | 0x0467);
    qtest_clock_step(s, ANALOG_NS);
    g_assert_cmphex(analog_read_byte(s, ANALOG4, 0x0467), ==, 0xb3);
    g_assert_cmpuint(qom_uint(s, "/machine/soc/sar", "i2c-completions"), ==,
                     ARRAY_SIZE(pairs) * 3 + 3);
    qtest_quit(s);
}

static void test_sar_i2c_reject(void)
{
    static const uint32_t invalid[] = {
        ANALOG_WRITE | 0x550167 | ANALOG_BUSY, /* Busy is readonly. */
        ANALOG_WRITE | 0x550167 | (1U << 31),
        0x550167, /* Read command must not supply data. */
        ANALOG_WRITE | 0x550166, /* Unknown block. */
        ANALOG_WRITE | 0x550367, /* Unreviewed register. */
    };
    QTestState *s = start_analog();
    uint32_t command = ANALOG_WRITE | 0x880167;

    for (int i = 0; i < ARRAY_SIZE(invalid); i++) {
        qtest_writel(s, ANALOG4, invalid[i]);
        g_assert_cmphex(qtest_readl(s, ANALOG4), ==, 0);
    }
    qtest_writeb(s, ANALOG4, 0x67);
    qtest_writew(s, ANALOG4, 0x0167);
    qtest_writel(s, ANALOG4, command);
    /* No busy replacement. */
    qtest_writel(s, ANALOG4, ANALOG_WRITE | 0x990267);
    qtest_writel(s, ANALOG4 - 4, command); /* Unreviewed host1/3 holes. */
    qtest_writel(s, ANALOG0 + 4, command);
    qtest_writel(s, ANALOG2, command); /* No cross-host block aliasing. */
    qtest_clock_step(s, ANALOG_NS);
    g_assert_cmphex(qtest_readl(s, ANALOG4), ==, command);
    g_assert_cmpuint(qom_uint(s, "/machine/soc/sar", "i2c-completions"), ==, 1);
    g_assert_cmphex(analog_read_byte(s, ANALOG4, 0x0167), ==, 0x88);
    g_assert_cmphex(analog_read_byte(s, ANALOG4, 0x0267), ==, 0);
    qtest_quit(s);
}

static void test_sar_i2c_reset(void)
{
    QTestState *s = start_analog();

    /* Independent-host completion is a declared policy, not bus arbitration. */
    qtest_writel(s, ANALOG0, ANALOG_WRITE | 0x080f77);
    qtest_clock_step(s, ANALOG_NS / 2);
    qtest_writel(s, ANALOG2, ANALOG_WRITE | 0x01086a);
    qtest_clock_step(s, ANALOG_NS / 2);
    g_assert_cmphex(qtest_readl(s, ANALOG0) & ANALOG_BUSY, ==, 0);
    g_assert_cmphex(qtest_readl(s, ANALOG2) & ANALOG_BUSY, ==, ANALOG_BUSY);
    gpio_reset(s);
    qtest_clock_step(s, 2 * ANALOG_NS);
    g_assert_cmphex(qtest_readl(s, ANALOG0), ==, 0);
    g_assert_cmphex(qtest_readl(s, ANALOG2), ==, 0);
    g_assert_cmpuint(qom_uint(s, "/machine/soc/sar", "i2c-completions"), ==, 0);
    g_assert_cmphex(analog_read_byte(s, ANALOG0, 0x0f77), ==, 0);
    g_assert_cmphex(analog_read_byte(s, ANALOG2, 0x086a), ==, 0);
    qtest_quit(s);
}

static QTestState *start_analog_host1(void)
{
    return qtest_init("-machine esp8266,rtc-power-approx=on "
                      "-global driver=esp8266.sar,property=rf-i2c-host1-approx,value=on "
                      "-serial null -serial null");
}

static uint32_t analog_host1_read_byte(QTestState *s, uint32_t select)
{
    uint32_t value;

    qtest_writel(s, ANALOG1, select);
    value = qtest_readl(s, ANALOG1);
    g_assert_cmphex(value, ==, select | ANALOG_BUSY);
    qtest_clock_step(s, ANALOG_NS);
    value = qtest_readl(s, ANALOG1);
    g_assert_cmphex(value & ANALOG_BUSY, ==, 0);
    return (value >> 16) & 0xff;
}

static void test_sar_i2c_host1_gates(void)
{
    const uint32_t command = ANALOG_WRITE | 0x280062;

    for (unsigned flags = 0; flags < 4; flags++) {
        QTestState *s = qtest_initf("-machine esp8266,rtc-power-approx=%s "
            "-global driver=esp8266.sar,property=rf-i2c-host1-approx,value=%s "
            "-serial null -serial null",
            flags & 1 ? "on" : "off", flags & 2 ? "on" : "off");
        uint32_t value;

        qtest_writel(s, ANALOG1, command);
        qtest_clock_step(s, 2 * ANALOG_NS);
        value = qtest_readl(s, ANALOG1);
        g_assert_cmphex(value, ==, flags == 3 ? command : 0);
        value = qom_uint(s, "/machine/soc/sar", "i2c-completions");
        g_assert_cmpuint(value, ==, flags == 3 ? 1 : 0);
        value = qom_uint(s, "/machine/soc/sar", "model-host1-completions");
        g_assert_cmpuint(value, ==, flags == 3 ? 1 : 0);
        value = qtest_readl(s, ANALOG2);
        g_assert_cmphex(value, ==, 0);
        qtest_quit(s);
    }
}

static void test_sar_i2c_host1_transfer(void)
{
    /* Actual SDK byte writes, not measured silicon defaults/calibration. */
    static const uint8_t registers[] = { 0, 4, 10, 11 };
    static const uint8_t data[] = { 40, 175, 166, 192 };
    QTestState *s = start_analog_host1();
    uint32_t value;

    qtest_writel(s, RTC_PULSE_RESET_GUARD, PULSE_RESET_GUARD_VALUE);
    for (unsigned i = 0; i < ARRAY_SIZE(registers); i++) {
        uint32_t select = ANALOG_HOST1_BLOCK | (registers[i] << 8);
        uint32_t command = ANALOG_WRITE | select | (data[i] << 16);

        value = analog_host1_read_byte(s, select);
        g_assert_cmphex(value, ==, 0); /* Declared synthetic reset policy. */
        qtest_writel(s, ANALOG1, command);
        qtest_clock_step(s, ANALOG_NS - 1);
        value = qtest_readl(s, ANALOG1);
        g_assert_cmphex(value, ==, command | ANALOG_BUSY);
        qtest_writel(s, ANALOG1, select); /* A busy host cannot be replaced. */
        qtest_clock_step(s, 1);
        value = qtest_readl(s, ANALOG1);
        g_assert_cmphex(value, ==, command);
        value = analog_host1_read_byte(s, select);
        g_assert_cmphex(value, ==, data[i]);
    }
    value = qom_uint(s, "/machine/soc/sar", "i2c-completions");
    g_assert_cmpuint(value, ==, 3 * ARRAY_SIZE(registers));
    value = qom_uint(s, "/machine/soc/sar", "model-host1-completions");
    g_assert_cmpuint(value, ==, 3 * ARRAY_SIZE(registers));
    value = analog_host1_read_byte(s, 0x0462);
    value = (value & ~0x1cU) | 0x14U; /* Masked software RMW, no analog claim. */
    qtest_writel(s, ANALOG1, ANALOG_WRITE | 0x0462 | (value << 16));
    qtest_clock_step(s, ANALOG_NS);
    value = analog_host1_read_byte(s, 0x0462);
    g_assert_cmphex(value, ==, 0xb7);
    value = qtest_readl(s, 0x3ff00014);
    g_assert_cmphex(value, ==, 0);
    value = qtest_readl(s, RTC_PULSE_RESET_GUARD);
    g_assert_cmphex(value, ==, PULSE_RESET_GUARD_VALUE);
    value = qom_uint(s, "/machine/soc/sar", "clock-profile");
    g_assert_cmphex(value, ==, 0);
    qtest_quit(s);
}

static void test_sar_i2c_host1_reject_reset(void)
{
    static const uint32_t rejected[] = {
        0x01000061, 0x01000162, 0x01000c62, 0x02000062,
        0x80000062, 0x00010062,
    };
    const uint32_t command = ANALOG_WRITE | 0x280062;
    QTestState *s = start_analog_host1();
    uint32_t value;

    for (unsigned i = 0; i < ARRAY_SIZE(rejected); i++) {
        qtest_writel(s, ANALOG1, rejected[i]);
        qtest_clock_step(s, ANALOG_NS);
        value = qtest_readl(s, ANALOG1);
        g_assert_cmphex(value, ==, 0);
    }
    qtest_writeb(s, ANALOG1, ANALOG_HOST1_BLOCK);
    qtest_writew(s, ANALOG1, ANALOG_HOST1_BLOCK);
    qtest_writel(s, ANALOG1 + 1, command);
    qtest_writel(s, ANALOG1 + 8, command); /* ROM host3 remains unsupported. */
    qtest_writel(s, ANALOG0, command);
    qtest_writel(s, ANALOG2, command);
    qtest_writel(s, ANALOG4, command);
    qtest_clock_step(s, 2 * ANALOG_NS);
    value = qom_uint(s, "/machine/soc/sar", "i2c-completions");
    g_assert_cmpuint(value, ==, 0);
    value = qtest_readl(s, ANALOG1);
    g_assert_cmphex(value, ==, 0);

    qtest_writel(s, ANALOG1, command);
    qtest_clock_step(s, ANALOG_NS / 2);
    qtest_writel(s, ANALOG2, ANALOG_WRITE | 0x01086a);
    qtest_clock_step(s, ANALOG_NS / 2);
    value = qtest_readl(s, ANALOG1);
    g_assert_cmphex(value, ==, command);
    value = qtest_readl(s, ANALOG2);
    g_assert_cmphex(value & ANALOG_BUSY, ==, ANALOG_BUSY);
    value = qom_uint(s, "/machine/soc/sar", "i2c-completions");
    g_assert_cmpuint(value, ==, 1);
    gpio_reset(s); /* Cancel the pending even-host transaction too. */
    qtest_clock_step(s, 2 * ANALOG_NS);
    value = qtest_readl(s, ANALOG1);
    g_assert_cmphex(value, ==, 0);
    value = qtest_readl(s, ANALOG2);
    g_assert_cmphex(value, ==, 0);
    value = qom_uint(s, "/machine/soc/sar", "i2c-completions");
    g_assert_cmpuint(value, ==, 0);
    value = analog_host1_read_byte(s, ANALOG_HOST1_BLOCK);
    g_assert_cmphex(value, ==, 0);
    qtest_writel(s, ANALOG1, command);
    gpio_reset(s); /* Reset also cancels a pending host1 transaction. */
    qtest_clock_step(s, 2 * ANALOG_NS);
    value = qtest_readl(s, ANALOG1);
    g_assert_cmphex(value, ==, 0);
    value = qom_uint(s, "/machine/soc/sar", "i2c-completions");
    g_assert_cmpuint(value, ==, 0);
    value = qom_uint(s, "/machine/soc/sar", "model-host1-completions");
    g_assert_cmpuint(value, ==, 0);
    qtest_quit(s);
}

static QTestState *start_analog_channel(void)
{
    return qtest_init("-machine esp8266,rtc-power-approx=on "
        "-global driver=esp8266.sar,property=rf-i2c-host1-approx,value=on "
        "-global driver=esp8266.sar,property=rf-i2c-channel-approx,value=on "
        "-serial null -serial null");
}

static uint32_t channel_read_byte(QTestState *s, uint32_t address,
                                  uint32_t select)
{
    uint32_t value;

    qtest_writel(s, address, select);
    value = qtest_readl(s, address);
    g_assert_cmphex(value, ==, select | ANALOG_BUSY);
    qtest_clock_step(s, ANALOG_NS);
    value = qtest_readl(s, address);
    g_assert_cmphex(value & ANALOG_BUSY, ==, 0);
    return (value >> 16) & 0xff;
}

static void test_sar_channel_gates(void)
{
    const uint32_t host1 = ANALOG_WRITE | 0x600162;
    const uint32_t sdm = ANALOG_WRITE | 0xa50363;
    const uint32_t old = ANALOG_WRITE | 0x280062;

    for (unsigned flags = 0; flags < 8; flags++) {
        QTestState *s = qtest_initf(
            "-machine esp8266,rtc-power-approx=%s "
            "-global driver=esp8266.sar,property=rf-i2c-host1-approx,value=%s "
            "-global driver=esp8266.sar,property=rf-i2c-channel-approx,value=%s "
            "-serial null -serial null",
            flags & 1 ? "on" : "off", flags & 2 ? "on" : "off",
            flags & 4 ? "on" : "off");
        uint32_t value;

        qtest_writel(s, ANALOG1, host1);
        qtest_writel(s, ANALOG0, sdm);
        qtest_clock_step(s, ANALOG_NS);
        value = qtest_readl(s, ANALOG1);
        g_assert_cmphex(value, ==, flags == 7 ? host1 : 0);
        value = qtest_readl(s, ANALOG0);
        g_assert_cmphex(value, ==, flags == 7 ? sdm : 0);
        qtest_writel(s, ANALOG1, old); /* The original host1 option is unchanged. */
        qtest_clock_step(s, ANALOG_NS);
        value = qtest_readl(s, ANALOG1);
        g_assert_cmphex(value, ==, (flags & 3) == 3 ? old : 0);
        value = qom_uint(s, "/machine/soc/sar", "model-host1-completions");
        g_assert_cmpuint(value, ==, flags == 7 ? 2 : (flags == 3 ? 1 : 0));
        qtest_quit(s);
    }
}

static void test_sar_channel_banks_busy(void)
{
    static const uint32_t commands[] = {
        ANALOG_WRITE | (ANALOG_SDM_BEGIN << 16) | ANALOG_SDM_BLOCK,
        ANALOG_WRITE | 0x350363, ANALOG_WRITE | 0xa60463,
        ANALOG_WRITE | 0x7c0563,
        ANALOG_WRITE | (ANALOG_SDM_END << 16) | ANALOG_SDM_BLOCK,
    };
    QTestState *s = start_analog_channel();
    uint32_t value;

    for (unsigned i = 0; i < ARRAY_SIZE(commands); i++) {
        qtest_writel(s, ANALOG0, commands[i]);
        qtest_clock_step(s, ANALOG_NS - 1);
        value = qtest_readl(s, ANALOG0);
        g_assert_cmphex(value, ==, commands[i] | ANALOG_BUSY);
        qtest_clock_step(s, 1);
        value = qtest_readl(s, ANALOG0);
        g_assert_cmphex(value, ==, commands[i]);
    }
    value = channel_read_byte(s, ANALOG0, 0x0063);
    g_assert_cmphex(value, ==, ANALOG_SDM_END);
    value = channel_read_byte(s, ANALOG0, 0x0363);
    g_assert_cmphex(value, ==, 0x35);
    value = channel_read_byte(s, ANALOG0, 0x0463);
    g_assert_cmphex(value, ==, 0xa6);
    value = channel_read_byte(s, ANALOG0, 0x0563);
    g_assert_cmphex(value, ==, 0x7c);
    qtest_writel(s, ANALOG0, ANALOG_WRITE | 0x440f77);
    qtest_clock_step(s, ANALOG_NS);
    qtest_writel(s, ANALOG0, ANALOG_WRITE | 0x810363);
    qtest_writel(s, ANALOG0, ANALOG_WRITE | 0xcc0f77); /* Same host: cannot replace. */
    qtest_clock_step(s, ANALOG_NS);
    value = channel_read_byte(s, ANALOG0, 0x0f77);
    g_assert_cmphex(value, ==, 0x44);
    value = channel_read_byte(s, ANALOG0, 0x0363);
    g_assert_cmphex(value, ==, 0x81);
    qtest_writel(s, ANALOG0, ANALOG_WRITE | 0x550f77);
    qtest_writel(s, ANALOG0, ANALOG_WRITE | 0x990363); /* Reverse direction too. */
    qtest_clock_step(s, ANALOG_NS);
    value = channel_read_byte(s, ANALOG0, 0x0f77);
    g_assert_cmphex(value, ==, 0x55);
    value = channel_read_byte(s, ANALOG0, 0x0363);
    g_assert_cmphex(value, ==, 0x81);
    qtest_writel(s, ANALOG0, ANALOG_WRITE | 0x660363);
    qtest_clock_step(s, ANALOG_NS / 2);
    qtest_writel(s, ANALOG1, ANALOG_WRITE | 0x600162);
    qtest_clock_step(s, ANALOG_NS / 2);
    value = qtest_readl(s, ANALOG0);
    g_assert_cmphex(value, ==, ANALOG_WRITE | 0x660363);
    value = qtest_readl(s, ANALOG1);
    g_assert_cmphex(value & ANALOG_BUSY, ==, ANALOG_BUSY);
    qtest_clock_step(s, ANALOG_NS / 2);
    value = channel_read_byte(s, ANALOG1, 0x0162);
    g_assert_cmphex(value, ==, 96);
    value = qtest_readl(s, 0x3ff00014);
    g_assert_cmphex(value, ==, 0);
    value = qom_uint(s, "/machine/soc/sar", "clock-profile");
    g_assert_cmphex(value, ==, 0);
    qtest_quit(s);
}

static void test_sar_channel_reject_reset(void)
{
    static const uint32_t rejected0[] = {
        ANALOG_WRITE | 0x0063, ANALOG_WRITE | 0x010063,
        ANALOG_WRITE | 0x080063, ANALOG_WRITE | 0xff0063,
        ANALOG_WRITE | 0x010163, ANALOG_WRITE | 0x010263,
        ANALOG_WRITE | 0x010663, ANALOG_WRITE | 0x600162,
        0x80000363, ANALOG_BUSY | 0x0363, 0x00010363,
    };
    static const uint32_t rejected1[] = { 0x0562, 0x0762, 0x7f62,
                                         ANALOG_WRITE | 0x010363 };
    QTestState *s = start_analog_channel();
    uint32_t value;
    QDict *response;

    for (unsigned i = 0; i < ARRAY_SIZE(rejected0); i++) {
        qtest_writel(s, ANALOG0, rejected0[i]);
    }
    for (unsigned i = 0; i < ARRAY_SIZE(rejected1); i++) {
        qtest_writel(s, ANALOG1, rejected1[i]);
    }
    qtest_writeb(s, ANALOG0, ANALOG_SDM_BLOCK);
    qtest_writew(s, ANALOG0, ANALOG_SDM_BLOCK);
    qtest_writel(s, ANALOG0 + 1, ANALOG_WRITE | 0x350363);
    qtest_writel(s, ANALOG2, ANALOG_WRITE | 0x350363);
    qtest_writel(s, ANALOG4, ANALOG_WRITE | 0x350363);
    qtest_clock_step(s, 2 * ANALOG_NS);
    value = qom_uint(s, "/machine/soc/sar", "i2c-completions");
    g_assert_cmphex(value, ==, 0);
    qtest_writel(s, ANALOG0, ANALOG_WRITE | 0x350363);
    qtest_clock_step(s, ANALOG_NS);
    qtest_writel(s, ANALOG1, ANALOG_WRITE | 0x600162);
    qtest_writel(s, ANALOG0, ANALOG_WRITE | 0xa60463);
    gpio_reset(s); /* One host0 timer cancels pending work in either block. */
    qtest_clock_step(s, 2 * ANALOG_NS);
    value = qtest_readl(s, ANALOG0);
    g_assert_cmphex(value, ==, 0);
    value = qtest_readl(s, ANALOG1);
    g_assert_cmphex(value, ==, 0);
    value = qom_uint(s, "/machine/soc/sar", "i2c-completions");
    g_assert_cmphex(value, ==, 0);
    value = channel_read_byte(s, ANALOG0, 0x0363);
    g_assert_cmphex(value, ==, 0);
    value = channel_read_byte(s, ANALOG0, 0x0463);
    g_assert_cmphex(value, ==, 0);
    value = channel_read_byte(s, ANALOG1, 0x0162);
    g_assert_cmphex(value, ==, 0);
    response = qtest_qmp(s, "{ 'execute': 'qom-set', 'arguments': {"
        "'path': '/machine/soc/sar', 'property': 'rf-i2c-channel-approx', 'value': false } }");
    g_assert_true(qdict_haskey(response, "error"));
    qobject_unref(response);
    bool enabled = qtest_qom_get_bool(s, "/machine/soc/sar", "rf-i2c-channel-approx");

    g_assert_true(enabled);
    qtest_quit(s);
}

static void test_spi_read_modes(void)
{
    static const uint32_t modes[] = {
        0, 1U << 13, (1U << 13) | (1U << 14),
        (1U << 13) | (1U << 23), (1U << 13) | (1U << 20),
        (1U << 13) | (1U << 24),
    };
    g_autofree char *filename = NULL;
    g_autofree uint8_t *image = NULL;
    QTestState *s = start_spi_image(&filename, &image);

    qtest_writel(s, SPI0 + 4, (16U << 24) | 0x1234);
    for (int mode = 0; mode < ARRAY_SIZE(modes); mode++) {
        qtest_writel(s, SPI0 + 8, modes[mode]);
        qtest_writel(s, SPI0, 1U << 31);
        for (int i = 0; i < 4; i++) {
            /* Real flash gates quad output with its QE status bit. */
            g_assert_cmphex(qtest_readl(s, SPI0 + SPI_W0 + i * 4), ==,
                            mode < 4 ? ldl_le_p(image + 0x1234 + i * 4) :
                            0xffffffff);
        }
    }
    qtest_writel(s, SPI0 + 8, 1U << 13);
    qtest_writel(s, SPI0, 1U << 30); /* WREN */
    qtest_writel(s, SPI0 + 0x1c, (1U << 31) | (1U << 27));
    qtest_writel(s, SPI0 + 0x20, 15U << 17);
    qtest_writel(s, SPI0 + 0x24, (7U << 28) | 0x01); /* Two-byte WRSR. */
    qtest_writel(s, SPI0 + SPI_W0, 0x0200); /* SR1=0, SR2.QE=1. */
    qtest_writel(s, SPI0, 1U << 18);
    for (int mode = 4; mode < ARRAY_SIZE(modes); mode++) {
        qtest_writel(s, SPI0 + 8, modes[mode]);
        qtest_writel(s, SPI0, 1U << 31);
        for (int i = 0; i < 4; i++) {
            g_assert_cmphex(qtest_readl(s, SPI0 + SPI_W0 + i * 4), ==,
                            ldl_le_p(image + 0x1234 + i * 4));
        }
    }
    qtest_quit(s);
    check_spi_image_file(filename, image);
}

static uint8_t spi_status2(QTestState *s)
{
    uint32_t control = qtest_readl(s, SPI0 + 8);
    uint8_t status;

    qtest_writel(s, SPI0 + 8, 1U << 13);
    qtest_writel(s, SPI0 + 0x1c, (1U << 31) | (1U << 28));
    qtest_writel(s, SPI0 + 0x20, 7U << 8);
    qtest_writel(s, SPI0 + 0x24, (7U << 28) | 0x35);
    qtest_writel(s, SPI0, 1U << 18);
    status = qtest_readl(s, SPI0 + SPI_W0);
    qtest_writel(s, SPI0 + 8, control);
    return status;
}

static void test_spi_status_read_matrix(void)
{
    static const uint32_t modes[] = {
        0, 1U << 13, (1U << 13) | (1U << 14),
        (1U << 13) | (1U << 23), (1U << 13) | (1U << 20),
        (1U << 13) | (1U << 24), (1U << 24) | (1U << 23),
    };
    static const uint32_t offsets[] = {
        0, 0x1234, 0xfff0, 0x10000, 0xffff0, 0x1fffc0,
    };
    static const unsigned lengths[] = { 1, 7, 8, 31, 32, 64 };
    g_autofree char *filename = NULL;
    g_autofree uint8_t *image = NULL;
    QTestState *s = start_spi_image(&filename, &image);

    g_assert_cmphex(spi_status2(s) & 2, ==, 0);
    /* Actual ROM sequence: CTRL.bit22, WREN, RD_STATUS=0x0200, WRSR. */
    qtest_writel(s, SPI0 + 8, (1U << 13) | (1U << 22));
    qtest_writel(s, SPI0, 1U << 30);
    qtest_writel(s, SPI0 + 0x10, 0x0200);
    qtest_writel(s, SPI0, 1U << 26);
    g_assert_cmphex(spi_status2(s) & 2, ==, 2);
    /* One-byte status writes must leave the second status byte unchanged. */
    qtest_writel(s, SPI0 + 8, 1U << 13);
    qtest_writel(s, SPI0, 1U << 30);
    qtest_writel(s, SPI0 + 0x10, 0);
    qtest_writel(s, SPI0, 1U << 26);
    g_assert_cmphex(spi_status2(s) & 2, ==, 2);
    for (int mode = 0; mode < ARRAY_SIZE(modes); mode++) {
        qtest_writel(s, SPI0 + 8, modes[mode]);
        for (int address = 0; address < ARRAY_SIZE(offsets); address++) {
            for (int length = 0; length < ARRAY_SIZE(lengths); length++) {
                unsigned count = lengths[length];

                for (int word = 0; word < 16; word++) {
                    qtest_writel(s, SPI0 + SPI_W0 + word * 4, 0xa5a5a5a5);
                }
                qtest_writel(s, SPI0 + 4, (count << 24) | offsets[address]);
                qtest_writel(s, SPI0, 1U << 31);
                for (unsigned word = 0; word < 16; word++) {
                    uint32_t expected = 0;

                    for (unsigned byte = 0; byte < 4; byte++) {
                        unsigned index = word * 4 + byte;
                        uint8_t value = index < count ?
                            image[offsets[address] + index] : 0xa5;

                        expected |= (uint32_t)value << (byte * 8);
                    }
                    g_assert_cmphex(qtest_readl(s, SPI0 + SPI_W0 + word * 4),
                                    ==, expected);
                }
            }
        }
    }
    /* The two-byte form can also clear QE; the shared NOR enforces it. */
    qtest_writel(s, SPI0 + 8, (1U << 13) | (1U << 22));
    qtest_writel(s, SPI0, 1U << 30);
    qtest_writel(s, SPI0 + 0x10, 0);
    qtest_writel(s, SPI0, 1U << 26);
    g_assert_cmphex(spi_status2(s) & 2, ==, 0);
    qtest_writel(s, SPI0 + 8, (1U << 13) | (1U << 24));
    qtest_writel(s, SPI0 + 4, (8U << 24) | 0x10000);
    qtest_writel(s, SPI0, 1U << 31);
    g_assert_cmphex(qtest_readl(s, SPI0 + SPI_W0), ==, 0xffffffff);
    qtest_quit(s);
    check_spi_image_file(filename, image);
}

static void test_efuse_identity(void)
{
    for (int profile = 0; profile < 2; profile++) {
        uint32_t id = profile ? 0xabcdef : 0x123456;
        QTestState *s = qtest_init(profile ?
            "-machine esp8266 -serial null -serial null "
            "-global driver=esp8266.efuse,property=chip-id,value=0xabcdef" :
            "-machine esp8266 -serial null -serial null");
        uint32_t words[] = { (id & 0xff) << 24, id >> 8, 1U << 13, 0 };
        QDict *response;

        for (int reset = 0; reset < 2; reset++) {
            for (int word = 0; word < 4; word++) {
                g_assert_cmphex(qtest_readl(s, 0x3ff00050 + word * 4), ==,
                                words[word]);
                qtest_writel(s, 0x3ff00050 + word * 4, 0xffffffff);
                g_assert_cmphex(qtest_readl(s, 0x3ff00050 + word * 4), ==,
                                words[word]);
            }
            /* Official esptool chip_id() uses this byte ordering. */
            g_assert_cmphex((qtest_readl(s, 0x3ff00050) >> 24) |
                            (qtest_readl(s, 0x3ff00054) << 8), ==, id);
            gpio_reset(s);
        }
        response = qtest_qmp(s, "{ 'execute': 'qom-set', 'arguments': {"
            "'path': '/machine/soc/efuse', 'property': 'chip-id',"
            "'value': 1 } }");
        g_assert_true(qdict_haskey(response, "error"));
        qobject_unref(response);
        g_assert_cmphex(qtest_readl(s, 0x3ff00050), ==, words[0]);
        qtest_quit(s);
    }
}

static void test_phy_config(void)
{
    QTestState *s = qtest_init("-machine esp8266 -serial null -serial null");

    g_assert_cmphex(qtest_readl(s, 0x60009d74), ==, 0);
    qtest_writel(s, 0x60009d74, 0xeab4d027);
    g_assert_cmphex(qtest_readl(s, 0x60009d74), ==, 0xeab4d027);
    qtest_writel(s, 0x60009d74, 0xe690a568);
    g_assert_cmphex(qtest_readl(s, 0x60009d74), ==, 0xe690a568);
    qtest_writel(s, 0x60009d74, 0xffffffff);
    g_assert_cmphex(qtest_readl(s, 0x60009d74), ==, 0xe690a568);
    qtest_writel(s, 0x60009d74, 0);
    g_assert_cmphex(qtest_readl(s, 0x60009d74), ==, 0xe690a568);
    gpio_reset(s);
    g_assert_cmphex(qtest_readl(s, 0x60009d74), ==, 0);
    qtest_quit(s);
}

static void check_phy_sample(QTestState *s, uint32_t sample)
{
    uint32_t value = qtest_readl(s, PHY_SDK_BB_SAMPLE);

    g_assert_cmphex(value, ==, sample << PHY_SDK_BB_SAMPLE_SHIFT);
}

static void test_phy_bb_sample_input(void)
{
    for (unsigned flags = 0; flags < 8; flags++) {
        QTestState *s = qtest_initf(
            "-machine esp8266,rom-zero-clear=%s,rtc-power-approx=%s "
            "-serial null -serial null "
            "-global driver=esp8266.phy-config,property=bb-sample-approx,value=%s "
            "-global driver=esp8266.phy-config,property=sdk-bb-sample,value=%u",
            flags & 2 ? "on" : "off", flags & 4 ? "on" : "off",
            flags & 1 ? "on" : "off", PHY_SDK_BB_SAMPLE_FIXTURE);
        uint32_t expected = flags & 1 ? PHY_SDK_BB_SAMPLE_FIXTURE : 0;
        uint32_t word;

        qtest_writel(s, RTC_PULSE_RESET_GUARD, PULSE_RESET_GUARD_VALUE);
        check_phy_sample(s, expected);
        qtest_writel(s, PHY_SDK_BB_SAMPLE, 0xffffffff);
        qtest_writew(s, PHY_SDK_BB_SAMPLE, 0);
        qtest_writeb(s, PHY_SDK_BB_SAMPLE, 0);
        word = qtest_readb(s, PHY_SDK_BB_SAMPLE);
        g_assert_cmphex(word, ==, 0);
        word = qtest_readw(s, PHY_SDK_BB_SAMPLE);
        g_assert_cmphex(word, ==, 0);
        word = qtest_readl(s, PHY_SDK_BB_SAMPLE + 1);
        g_assert_cmphex(word, ==, 0);
        check_phy_sample(s, expected);

        /* This input does not implement a SAR-triggered capture/ready state. */
        qtest_writel(s, SAR_SDK_CONTROL, SAR_SDK_BB_EVM_PULSE);
        qtest_writel(s, SAR_SDK_CONTROL, 0);
        check_phy_sample(s, expected);
        word = qtest_readl(s, RTC_PULSE_RESET_GUARD);
        g_assert_cmphex(word, ==, PULSE_RESET_GUARD_VALUE);
        word = qtest_readl(s, 0x3ff00014);
        g_assert_cmphex(word, ==, 0);
        word = qom_uint(s, "/machine/soc/sar", "i2c-completions");
        g_assert_cmpuint(word, ==, 0);

        qtest_writel(s, PHY_CONFIG_WORD, PHY_CONFIG_SDK_DEFAULT);
        check_phy_sample(s, expected);
        word = qtest_readl(s, PHY_CONFIG_WORD);
        g_assert_cmphex(word, ==, PHY_CONFIG_SDK_DEFAULT);
        gpio_reset(s);
        word = qtest_readl(s, PHY_CONFIG_WORD);
        g_assert_cmphex(word, ==, 0);
        check_phy_sample(s, expected);
        qtest_quit(s);
    }
}

static void test_phy_bb_sample_limits(void)
{
    static const uint32_t samples[] = { 0, PHY_SDK_BB_SAMPLE_MAX };

    for (int i = 0; i < ARRAY_SIZE(samples); i++) {
        QTestState *s = qtest_initf(
            "-machine esp8266 -serial null -serial null "
            "-global driver=esp8266.phy-config,property=bb-sample-approx,value=on "
            "-global driver=esp8266.phy-config,property=sdk-bb-sample,value=%u",
            samples[i]);
        QDict *response;

        check_phy_sample(s, samples[i]);
        response = qtest_qmp(s, "{ 'execute': 'qom-set', 'arguments': {"
            "'path': '/machine/soc/phy-config', 'property': 'sdk-bb-sample',"
            "'value': 1 } }");
        g_assert_true(qdict_haskey(response, "error"));
        qobject_unref(response);
        response = qtest_qmp(s, "{ 'execute': 'qom-set', 'arguments': {"
            "'path': '/machine/soc/phy-config', 'property': 'bb-sample-approx',"
            "'value': false } }");
        g_assert_true(qdict_haskey(response, "error"));
        qobject_unref(response);
        check_phy_sample(s, samples[i]);
        gpio_reset(s);
        check_phy_sample(s, samples[i]);
        qtest_quit(s);
    }
}

static void check_phy_ant_word(QTestState *s, uint32_t address,
                               uint32_t expected)
{
    uint32_t value = qtest_readl(s, address);

    g_assert_cmphex(value, ==, expected);
}

static void test_phy_ant_init_latches(void)
{
    static const uint32_t addresses[] = {
        PHY_ANT_SET_WORD, PHY_ANT_FIELD_WORD, PHY_ANT_SELECT_WORD,
    };
    static const uint32_t values[] = {
        PHY_ANT_SET_VALUE, PHY_ANT_FIELD_VALUE, PHY_ANT_SELECT_VALUE,
    };

    for (unsigned flags = 0; flags < 16; flags++) {
        QTestState *s = qtest_initf(
            "-machine esp8266,rom-zero-clear=%s,rtc-power-approx=%s "
            "-serial null -serial null "
            "-global driver=esp8266.phy-config,"
            "property=ant-init-approx,value=%s "
            "-global driver=esp8266.phy-config,"
            "property=bb-sample-approx,value=%s "
            "-global driver=esp8266.phy-config,"
            "property=sdk-bb-sample,value=%u",
            flags & 4 ? "on" : "off", flags & 8 ? "on" : "off",
            flags & 1 ? "on" : "off", flags & 2 ? "on" : "off",
            PHY_SDK_BB_SAMPLE_FIXTURE);
        int64_t before_ns = qtest_clock_step(s, 0);
        int64_t after_ns;
        uint32_t word;

        qtest_writel(s, RTC_PULSE_RESET_GUARD, PULSE_RESET_GUARD_VALUE);
        for (unsigned i = 0; i < ARRAY_SIZE(addresses); i++) {
            check_phy_ant_word(s, addresses[i], 0);
            qtest_writeb(s, addresses[i], values[i]);
            qtest_writew(s, addresses[i], values[i]);
            check_phy_ant_word(s, addresses[i], 0);
        }
        /* Actual SDK operations, including its read/modify/write masks. */
        word = qtest_readl(s, PHY_ANT_SET_WORD);
        qtest_writel(s, PHY_ANT_SET_WORD, word | PHY_ANT_SET_VALUE);
        word = qtest_readl(s, PHY_ANT_FIELD_WORD);
        qtest_writel(s, PHY_ANT_FIELD_WORD,
                     (word & PHY_ANT_FIELD_KEEP) | PHY_ANT_FIELD_VALUE);
        qtest_writel(s, PHY_ANT_SELECT_WORD, PHY_ANT_SELECT_VALUE);
        for (unsigned i = 0; i < ARRAY_SIZE(addresses); i++) {
            uint32_t expected = flags & 1 ? values[i] : 0;

            check_phy_ant_word(s, addresses[i], expected);
            qtest_writel(s, addresses[i], values[i]);
            qtest_writel(s, addresses[i], 0);
            qtest_writel(s, addresses[i], values[i] | PHY_ANT_UNREVIEWED_BIT);
            qtest_writel(s, addresses[i], 0xffffffff);
            word = qtest_readb(s, addresses[i]);
            g_assert_cmphex(word, ==, 0);
            word = qtest_readw(s, addresses[i]);
            g_assert_cmphex(word, ==, 0);
            word = qtest_readl(s, addresses[i] + 1);
            g_assert_cmphex(word, ==, 0);
            check_phy_ant_word(s, addresses[i], expected);
        }
        qtest_writel(s, PHY_ANT_UNMAPPED_GAP, 0xffffffff);
        word = qtest_readl(s, PHY_ANT_UNMAPPED_GAP);
        g_assert_cmphex(word, ==, 0);
        word = qtest_readl(s, RTC_PULSE_RESET_GUARD);
        g_assert_cmphex(word, ==, PULSE_RESET_GUARD_VALUE);
        word = qtest_readl(s, 0x3ff00014);
        g_assert_cmphex(word, ==, 0);
        word = qom_uint(s, "/machine/soc/sar", "i2c-completions");
        g_assert_cmpuint(word, ==, 0);
        check_phy_sample(s, flags & 2 ? PHY_SDK_BB_SAMPLE_FIXTURE : 0);
        qtest_writel(s, PHY_CONFIG_WORD, PHY_CONFIG_SDK_DEFAULT);
        after_ns = qtest_clock_step(s, 0);
        g_assert_cmpint(after_ns, ==, before_ns);
        gpio_reset(s);
        for (unsigned i = 0; i < ARRAY_SIZE(addresses); i++) {
            check_phy_ant_word(s, addresses[i], 0);
        }
        word = qtest_readl(s, PHY_CONFIG_WORD);
        g_assert_cmphex(word, ==, 0);
        check_phy_sample(s, flags & 2 ? PHY_SDK_BB_SAMPLE_FIXTURE : 0);
        qtest_quit(s);
    }
}

static void test_phy_ant_init_property(void)
{
    for (int enabled = 0; enabled < 2; enabled++) {
        QTestState *s = qtest_initf(
            "-machine esp8266 -serial null -serial null "
            "-global driver=esp8266.phy-config,"
            "property=ant-init-approx,value=%s", enabled ? "on" : "off");
        bool retained = qtest_qom_get_bool(s, "/machine/soc/phy-config",
                                          "ant-init-approx");
        QDict *response;

        g_assert_cmpint(retained, ==, enabled);
        if (enabled) {
            response = qtest_qmp(s, "{ 'execute': 'qom-set', 'arguments': {"
                "'path': '/machine/soc/phy-config',"
                "'property': 'ant-init-approx', 'value': false } }");
        } else {
            response = qtest_qmp(s, "{ 'execute': 'qom-set', 'arguments': {"
                "'path': '/machine/soc/phy-config',"
                "'property': 'ant-init-approx', 'value': true } }");
        }
        g_assert_true(qdict_haskey(response, "error"));
        qobject_unref(response);
        retained = qtest_qom_get_bool(s, "/machine/soc/phy-config",
                                     "ant-init-approx");
        g_assert_cmpint(retained, ==, enabled);
        qtest_writel(s, PHY_ANT_SET_WORD, PHY_ANT_SET_VALUE);
        check_phy_ant_word(s, PHY_ANT_SET_WORD,
                           enabled ? PHY_ANT_SET_VALUE : 0);
        qtest_quit(s);
    }
}

static void check_phy_rf_init_seed(uint32_t seed, unsigned flags)
{
    QTestState *s = qtest_initf(
        "-machine esp8266,rom-zero-clear=%s,rtc-power-approx=%s "
        "-serial null -serial null "
        "-global driver=esp8266.phy-config,"
        "property=rf-init-word-approx,value=%s "
        "-global driver=esp8266.phy-config,"
        "property=ant-init-approx,value=%s "
        "-global driver=esp8266.phy-config,"
        "property=bb-sample-approx,value=%s "
        "-global driver=esp8266.phy-config,"
        "property=sdk-bb-sample,value=%u "
        "-global driver=esp8266.phy-config,"
        "property=sdk-rf-init-word,value=%u",
        flags & 8 ? "on" : "off", flags & 16 ? "on" : "off",
        flags & 1 ? "on" : "off", flags & 2 ? "on" : "off",
        flags & 4 ? "on" : "off", PHY_SDK_BB_SAMPLE_FIXTURE, seed);
    int64_t before_ns = qtest_clock_step(s, 0);
    int64_t after_ns;
    uint32_t expected = flags & 1 ? seed : 0;
    uint32_t word;

    check_phy_ant_word(s, PHY_RF_INIT_WORD, expected);
    qtest_writel(s, PHY_RF_INIT_WORD, expected);
    check_phy_ant_word(s, PHY_RF_INIT_WORD, expected);
    /* Exact observed RMW masks; no physical clearing effect is inferred. */
    word = qtest_readl(s, PHY_RF_INIT_WORD);
    qtest_writel(s, PHY_RF_INIT_WORD, word & PHY_RF_INIT_CLEAR23_24);
    expected &= PHY_RF_INIT_CLEAR23_24;
    check_phy_ant_word(s, PHY_RF_INIT_WORD, expected);
    word = qtest_readl(s, PHY_RF_INIT_WORD);
    qtest_writel(s, PHY_RF_INIT_WORD, word & PHY_RF_INIT_CLEAR27);
    expected &= PHY_RF_INIT_CLEAR27;
    check_phy_ant_word(s, PHY_RF_INIT_WORD, expected);
    word = qtest_readl(s, PHY_RF_INIT_WORD);
    qtest_writel(s, PHY_RF_INIT_WORD,
                 (word & PHY_RF_INIT_CLEAR23_24) | PHY_RF_INIT_VALUE);
    expected = flags & 1 ? expected | PHY_RF_INIT_VALUE : 0;
    check_phy_ant_word(s, PHY_RF_INIT_WORD, expected);
    qtest_writel(s, PHY_RF_INIT_WORD, expected ^ (1U << 24));
    qtest_writel(s, PHY_RF_INIT_WORD, expected ^ (1U << 27));
    qtest_writel(s, PHY_RF_INIT_WORD, expected ^ 1U);
    qtest_writeb(s, PHY_RF_INIT_WORD, 0);
    qtest_writew(s, PHY_RF_INIT_WORD, 0);
    qtest_writew(s, PHY_RF_INIT_WORD + 1, 0xffff);
    qtest_writel(s, PHY_RF_INIT_WORD + 1, 0xffffffff);
    check_phy_ant_word(s, PHY_RF_INIT_WORD, expected);
    word = qtest_readb(s, PHY_RF_INIT_WORD);
    g_assert_cmphex(word, ==, 0);
    word = qtest_readw(s, PHY_RF_INIT_WORD);
    g_assert_cmphex(word, ==, 0);
    word = qtest_readl(s, PHY_RF_INIT_WORD + 1);
    g_assert_cmphex(word, ==, 0);
    word = qtest_readl(s, PHY_RF_INIT_WORD);
    qtest_writel(s, PHY_RF_INIT_WORD, word & PHY_RF_INIT_CLEAR27);
    check_phy_ant_word(s, PHY_RF_INIT_WORD, expected);
    word = qtest_readl(s, PHY_RF_INIT_WORD);
    qtest_writel(s, PHY_RF_INIT_WORD, word & PHY_RF_INIT_CLEAR23_24);
    expected &= PHY_RF_INIT_CLEAR23_24;
    check_phy_ant_word(s, PHY_RF_INIT_WORD, expected);
    word = qtest_readl(s, PHY_RF_INIT_WORD);
    qtest_writel(s, PHY_RF_INIT_WORD,
                 (word & PHY_RF_INIT_CLEAR23_24) | PHY_RF_INIT_VALUE);
    expected = flags & 1 ? expected | PHY_RF_INIT_VALUE : 0;
    check_phy_ant_word(s, PHY_RF_INIT_WORD, expected);
    qtest_writel(s, PHY_RF_INIT_WORD - 4, 0xffffffff);
    qtest_writel(s, PHY_RF_INIT_WORD + 4, 0xffffffff);
    check_phy_ant_word(s, PHY_RF_INIT_WORD - 4, 0);
    check_phy_ant_word(s, PHY_RF_INIT_WORD + 4, 0);
    qtest_writel(s, PHY_ANT_SET_WORD, PHY_ANT_SET_VALUE);
    check_phy_ant_word(s, PHY_ANT_SET_WORD,
                       flags & 2 ? PHY_ANT_SET_VALUE : 0);
    check_phy_sample(s, flags & 4 ? PHY_SDK_BB_SAMPLE_FIXTURE : 0);
    qtest_writel(s, RTC_PULSE_RESET_GUARD, PULSE_RESET_GUARD_VALUE);
    word = qtest_readl(s, RTC_PULSE_RESET_GUARD);
    g_assert_cmphex(word, ==, PULSE_RESET_GUARD_VALUE);
    word = qom_uint(s, "/machine/soc/sar", "i2c-completions");
    g_assert_cmpuint(word, ==, 0);
    word = qtest_readl(s, 0x3ff00014);
    g_assert_cmphex(word, ==, 0);
    after_ns = qtest_clock_step(s, 0);
    g_assert_cmpint(after_ns, ==, before_ns);
    gpio_reset(s);
    check_phy_ant_word(s, PHY_RF_INIT_WORD, flags & 1 ? seed : 0);
    check_phy_ant_word(s, PHY_ANT_SET_WORD, 0);
    check_phy_sample(s, flags & 4 ? PHY_SDK_BB_SAMPLE_FIXTURE : 0);
    word = qom_uint(s, "/machine/soc/phy-config", "sdk-rf-init-word");
    g_assert_cmphex(word, ==, seed);
    word = qtest_readl(s, PHY_RF_INIT_WORD);
    qtest_writel(s, PHY_RF_INIT_WORD,
                 (word & PHY_RF_INIT_CLEAR23_24) | PHY_RF_INIT_VALUE);
    expected = flags & 1 ? (seed & PHY_RF_INIT_CLEAR23_24) |
                          PHY_RF_INIT_VALUE : 0;
    check_phy_ant_word(s, PHY_RF_INIT_WORD, expected);
    qtest_quit(s);
}

static void test_phy_rf_init_word(void)
{
    static const uint32_t seeds[] = {
        0, PHY_RF_INIT_SOURCE_FIELDS, PHY_RF_INIT_FIXTURE_SEED, UINT32_MAX,
    };

    for (unsigned i = 0; i < ARRAY_SIZE(seeds); i++) {
        for (unsigned flags = 0; flags < 32; flags++) {
            check_phy_rf_init_seed(seeds[i], flags);
        }
    }
}

static void test_phy_rf_init_property(void)
{
    for (int enabled = 0; enabled < 2; enabled++) {
        QTestState *s = qtest_initf(
            "-machine esp8266 -serial null -serial null "
            "-global driver=esp8266.phy-config,"
            "property=rf-init-word-approx,value=%s "
            "-global driver=esp8266.phy-config,"
            "property=sdk-rf-init-word,value=%u",
            enabled ? "on" : "off", PHY_RF_INIT_FIXTURE_SEED);
        bool retained = qtest_qom_get_bool(s, "/machine/soc/phy-config",
                                          "rf-init-word-approx");
        QDict *response;
        uint32_t seed;

        g_assert_cmpint(retained, ==, enabled);
        if (enabled) {
            response = qtest_qmp(s, "{ 'execute': 'qom-set', 'arguments': {"
                "'path': '/machine/soc/phy-config',"
                "'property': 'rf-init-word-approx', 'value': false } }");
        } else {
            response = qtest_qmp(s, "{ 'execute': 'qom-set', 'arguments': {"
                "'path': '/machine/soc/phy-config',"
                "'property': 'rf-init-word-approx', 'value': true } }");
        }
        g_assert_true(qdict_haskey(response, "error"));
        qobject_unref(response);
        retained = qtest_qom_get_bool(s, "/machine/soc/phy-config",
                                     "rf-init-word-approx");
        g_assert_cmpint(retained, ==, enabled);
        response = qtest_qmp(s, "{ 'execute': 'qom-set', 'arguments': {"
            "'path': '/machine/soc/phy-config',"
            "'property': 'sdk-rf-init-word', 'value': 0 } }");
        g_assert_true(qdict_haskey(response, "error"));
        qobject_unref(response);
        seed = qom_uint(s, "/machine/soc/phy-config", "sdk-rf-init-word");

        g_assert_cmphex(seed, ==, PHY_RF_INIT_FIXTURE_SEED);
        check_phy_ant_word(s, PHY_RF_INIT_WORD,
                           enabled ? PHY_RF_INIT_FIXTURE_SEED : 0);
        qtest_quit(s);
    }
}

static void test_phy_pbus_word(void)
{
    static const uint32_t seeds[] = {
        0, PHY_PBUS_FIXTURE_SEED, PHY_PBUS_ROM_WAIT_BIT, UINT32_MAX,
    };

    for (unsigned i = 0; i < ARRAY_SIZE(seeds); i++) {
        for (unsigned flags = 0; flags < 4; flags++) {
            bool enabled = flags & 1;
            bool others = flags & 2;
            uint32_t seed = seeds[i];
            QTestState *s = qtest_initf(
                "-machine esp8266 -serial null -serial null "
                "-global driver=esp8266.phy-config,property=pbus-word-approx,value=%s "
                "-global driver=esp8266.phy-config,property=sdk-pbus-word,value=%u "
                "-global driver=esp8266.phy-config,property=rf-init-word-approx,value=%s "
                "-global driver=esp8266.phy-config,property=ant-init-approx,value=%s "
                "-global driver=esp8266.phy-config,property=bb-sample-approx,value=%s",
                enabled ? "on" : "off", seed, others ? "on" : "off",
                others ? "on" : "off", others ? "on" : "off");
            int64_t before = qtest_clock_step(s, 0);
            int64_t after;
            uint32_t expected = enabled ? seed : 0;
            uint32_t actual;

            check_phy_ant_word(s, PHY_PBUS_WORD, expected);
            qtest_writel(s, RTC_PULSE_RESET_GUARD, PULSE_RESET_GUARD_VALUE);
            qtest_writel(s, PHY_PBUS_WORD, expected);
            check_phy_ant_word(s, PHY_PBUS_WORD, expected);
            actual = qtest_readl(s, PHY_PBUS_WORD);
            qtest_writel(s, PHY_PBUS_WORD,
                         (actual & PHY_PBUS_SDK_KEEP) | PHY_PBUS_SDK_FIELD);
            expected = enabled ? (seed & PHY_PBUS_SDK_KEEP) |
                                 PHY_PBUS_SDK_FIELD : 0;
            check_phy_ant_word(s, PHY_PBUS_WORD, expected);
            actual = qtest_readl(s, PHY_PBUS_WORD);
            g_assert_cmphex(actual & PHY_PBUS_ROM_WAIT_BIT, ==,
                            enabled ? seed & PHY_PBUS_ROM_WAIT_BIT : 0);
            /* QTest does not expose MemTxResult. These check nonmutation. */
            qtest_writel(s, PHY_PBUS_WORD, expected ^ PHY_PBUS_ROM_WAIT_BIT);
            qtest_writel(s, PHY_PBUS_WORD, expected ^ 1U);
            qtest_writel(s, PHY_PBUS_WORD, expected ^ (1U << 24));
            qtest_writeb(s, PHY_PBUS_WORD, 0);
            qtest_writew(s, PHY_PBUS_WORD, 0);
            qtest_writel(s, PHY_PBUS_WORD + 1, UINT32_MAX);
            check_phy_ant_word(s, PHY_PBUS_WORD, expected);
            actual = qtest_readb(s, PHY_PBUS_WORD);
            g_assert_cmphex(actual, ==, 0);
            actual = qtest_readw(s, PHY_PBUS_WORD);
            g_assert_cmphex(actual, ==, 0);
            actual = qtest_readl(s, PHY_PBUS_WORD + 1);
            g_assert_cmphex(actual, ==, 0);
            actual = qtest_readl(s, RTC_PULSE_RESET_GUARD);
            g_assert_cmphex(actual, ==, PULSE_RESET_GUARD_VALUE);
            after = qtest_clock_step(s, 0);
            g_assert_cmpint(after, ==, before);
            gpio_reset(s);
            check_phy_ant_word(s, PHY_PBUS_WORD, enabled ? seed : 0);
            qtest_quit(s);
        }
    }
}

static void test_phy_pbus_property(void)
{
    for (int enabled = 0; enabled < 2; enabled++) {
        QTestState *s = qtest_initf(
            "-machine esp8266 -serial null -serial null "
            "-global driver=esp8266.phy-config,property=pbus-word-approx,value=%s "
            "-global driver=esp8266.phy-config,property=sdk-pbus-word,value=%u",
            enabled ? "on" : "off", PHY_PBUS_FIXTURE_SEED);
        QDict *response;

        /* JSON %s is a string, so use actual booleans to test immutability. */
        if (enabled) {
            response = qtest_qmp(s, "{ 'execute': 'qom-set', 'arguments': {"
                "'path': '/machine/soc/phy-config',"
                "'property': 'pbus-word-approx', 'value': false } }");
        } else {
            response = qtest_qmp(s, "{ 'execute': 'qom-set', 'arguments': {"
                "'path': '/machine/soc/phy-config',"
                "'property': 'pbus-word-approx', 'value': true } }");
        }
        g_assert_true(qdict_haskey(response, "error"));
        qobject_unref(response);
        response = qtest_qmp(s, "{ 'execute': 'qom-set', 'arguments': {"
            "'path': '/machine/soc/phy-config',"
            "'property': 'sdk-pbus-word', 'value': 0 } }");
        g_assert_true(qdict_haskey(response, "error"));
        qobject_unref(response);
        bool retained = qtest_qom_get_bool(s, "/machine/soc/phy-config",
                                          "pbus-word-approx");
        uint32_t seed = qom_uint(s, "/machine/soc/phy-config", "sdk-pbus-word");
        g_assert_cmpint(retained, ==, enabled);
        g_assert_cmphex(seed, ==, PHY_PBUS_FIXTURE_SEED);
        check_phy_ant_word(s, PHY_PBUS_WORD,
                           enabled ? PHY_PBUS_FIXTURE_SEED : 0);
        qtest_quit(s);
    }
}

static void test_phy_rf_init_field(void)
{
    static const uint32_t seeds[] = {
        0, PHY_RF_FIELD_FIXTURE, PHY_RF_FIELD_MASK, UINT32_MAX,
    };

    for (unsigned i = 0; i < ARRAY_SIZE(seeds); i++) {
        for (unsigned flags = 0; flags < 4; flags++) {
            bool enabled = flags & 1;
            bool others = flags & 2;
            uint32_t seed = seeds[i];
            QTestState *s = qtest_initf(
                "-machine esp8266 -serial null -serial null "
                "-global driver=esp8266.phy-config,property=rf-init-field-approx,value=%s "
                "-global driver=esp8266.phy-config,property=sdk-rf-init-field-word,value=%u "
                "-global driver=esp8266.phy-config,property=rf-init-word-approx,value=%s "
                "-global driver=esp8266.phy-config,property=ant-init-approx,value=%s "
                "-global driver=esp8266.phy-config,property=bb-sample-approx,value=%s "
                "-global driver=esp8266.phy-config,property=pbus-word-approx,value=%s "
                "-global driver=esp8266.phy-config,property=sdk-pbus-word,value=%u",
                enabled ? "on" : "off", seed, others ? "on" : "off",
                others ? "on" : "off", others ? "on" : "off",
                others ? "on" : "off", PHY_PBUS_FIXTURE_SEED);
            int64_t before = qtest_clock_step(s, 0);
            int64_t after;
            uint32_t expected = enabled ? seed : 0;
            uint32_t actual;

            check_phy_ant_word(s, PHY_RF_FIELD_WORD, expected);
            check_phy_ant_word(s, PHY_PBUS_WORD,
                               others ? PHY_PBUS_FIXTURE_SEED : 0);
            qtest_writel(s, RTC_PULSE_RESET_GUARD, PULSE_RESET_GUARD_VALUE);
            qtest_writel(s, PHY_RF_FIELD_WORD, expected);
            check_phy_ant_word(s, PHY_RF_FIELD_WORD, expected);
            check_phy_ant_word(s, PHY_PBUS_WORD,
                               others ? PHY_PBUS_FIXTURE_SEED : 0);
            actual = qtest_readl(s, PHY_RF_FIELD_WORD);
            qtest_writel(s, PHY_RF_FIELD_WORD,
                         (actual & PHY_RF_FIELD_KEEP) | PHY_RF_FIELD_VALUE);
            expected = enabled ? (seed & PHY_RF_FIELD_KEEP) |
                                 PHY_RF_FIELD_VALUE : 0;
            check_phy_ant_word(s, PHY_RF_FIELD_WORD, expected);
            check_phy_ant_word(s, PHY_PBUS_WORD,
                               others ? PHY_PBUS_FIXTURE_SEED : 0);
            actual = qtest_readl(s, PHY_RF_FIELD_WORD);
            g_assert_cmphex(actual & PHY_RF_FIELD_PRESERVED_HIGH_BITS, ==,
                            enabled ? seed & PHY_RF_FIELD_PRESERVED_HIGH_BITS : 0);
            /* QTest does not expose MemTxResult. These check nonmutation. */
            qtest_writel(s, PHY_RF_FIELD_WORD, expected ^ PHY_RF_FIELD_PRESERVED_HIGH_BITS);
            qtest_writel(s, PHY_RF_FIELD_WORD, expected ^ 1U);
            qtest_writel(s, PHY_RF_FIELD_WORD, expected ^ (1U << 28));
            qtest_writel(s, PHY_RF_FIELD_WORD, expected ^ (1U << 29));
            qtest_writel(s, PHY_RF_FIELD_WORD, expected ^ (1U << 24));
            qtest_writeb(s, PHY_RF_FIELD_WORD, 0);
            qtest_writew(s, PHY_RF_FIELD_WORD, 0);
            qtest_writel(s, PHY_RF_FIELD_WORD + 1, UINT32_MAX);
            check_phy_ant_word(s, PHY_RF_FIELD_WORD, expected);
            check_phy_ant_word(s, PHY_PBUS_WORD,
                               others ? PHY_PBUS_FIXTURE_SEED : 0);
            actual = qtest_readb(s, PHY_RF_FIELD_WORD);
            g_assert_cmphex(actual, ==, 0);
            actual = qtest_readw(s, PHY_RF_FIELD_WORD);
            g_assert_cmphex(actual, ==, 0);
            actual = qtest_readl(s, PHY_RF_FIELD_WORD + 1);
            g_assert_cmphex(actual, ==, 0);
            actual = qtest_readl(s, RTC_PULSE_RESET_GUARD);
            g_assert_cmphex(actual, ==, PULSE_RESET_GUARD_VALUE);
            after = qtest_clock_step(s, 0);
            g_assert_cmpint(after, ==, before);
            gpio_reset(s);
            check_phy_ant_word(s, PHY_RF_FIELD_WORD, enabled ? seed : 0);
            qtest_quit(s);
        }
    }
}

static void test_phy_rf_field_property(void)
{
    for (int enabled = 0; enabled < 2; enabled++) {
        QTestState *s = qtest_initf(
            "-machine esp8266 -serial null -serial null "
            "-global driver=esp8266.phy-config,property=rf-init-field-approx,value=%s "
            "-global driver=esp8266.phy-config,property=sdk-rf-init-field-word,value=%u",
            enabled ? "on" : "off", PHY_RF_FIELD_FIXTURE);
        QDict *response;

        /* JSON %s is a string, so use actual booleans to test immutability. */
        if (enabled) {
            response = qtest_qmp(s, "{ 'execute': 'qom-set', 'arguments': {"
                "'path': '/machine/soc/phy-config',"
                "'property': 'rf-init-field-approx', 'value': false } }");
        } else {
            response = qtest_qmp(s, "{ 'execute': 'qom-set', 'arguments': {"
                "'path': '/machine/soc/phy-config',"
                "'property': 'rf-init-field-approx', 'value': true } }");
        }
        g_assert_true(qdict_haskey(response, "error"));
        qobject_unref(response);
        response = qtest_qmp(s, "{ 'execute': 'qom-set', 'arguments': {"
            "'path': '/machine/soc/phy-config',"
            "'property': 'sdk-rf-init-field-word', 'value': 0 } }");
        g_assert_true(qdict_haskey(response, "error"));
        qobject_unref(response);
        bool retained = qtest_qom_get_bool(s, "/machine/soc/phy-config",
                                          "rf-init-field-approx");
        uint32_t seed = qom_uint(s, "/machine/soc/phy-config", "sdk-rf-init-field-word");
        g_assert_cmpint(retained, ==, enabled);
        g_assert_cmphex(seed, ==, PHY_RF_FIELD_FIXTURE);
        check_phy_ant_word(s, PHY_RF_FIELD_WORD,
                           enabled ? PHY_RF_FIELD_FIXTURE : 0);
        qtest_quit(s);
    }
}

static void test_phy_mac_control(void)
{
    static const uint32_t seeds[] = {
        0, PHY_MAC_FIXTURE, PHY_MAC_CLEAR_BIT1, UINT32_MAX,
    };

    for (unsigned i = 0; i < ARRAY_SIZE(seeds); i++) {
        for (unsigned flags = 0; flags < 4; flags++) {
            bool enabled = flags & 1;
            bool others = flags & 2;
            uint32_t seed = seeds[i];
            QTestState *s = qtest_initf(
                "-machine esp8266 -serial null -serial null "
                "-global driver=esp8266.phy-config,property=mac-phy-control-approx,value=%s "
                "-global driver=esp8266.phy-config,property=sdk-mac-phy-control,value=%u "
                "-global driver=esp8266.phy-config,property=rf-init-word-approx,value=%s "
                "-global driver=esp8266.phy-config,property=ant-init-approx,value=%s "
                "-global driver=esp8266.phy-config,property=bb-sample-approx,value=%s",
                enabled ? "on" : "off", seed, others ? "on" : "off",
                others ? "on" : "off", others ? "on" : "off");
            int64_t before = qtest_clock_step(s, 0);
            int64_t after;
            uint32_t expected = enabled ? seed : 0;
            uint32_t actual;

            check_phy_ant_word(s, PHY_MAC_CONTROL, expected);
            actual = qtest_readl(s, 0x3ff20c20);
            g_assert_cmphex(actual, ==, 0); /* No fabricated WDEV IRQ event. */
            qtest_writel(s, RTC_PULSE_RESET_GUARD, PULSE_RESET_GUARD_VALUE);
            qtest_writel(s, PHY_MAC_CONTROL, expected);
            check_phy_ant_word(s, PHY_MAC_CONTROL, expected);
            actual = qtest_readl(s, 0x3ff20c20);
            g_assert_cmphex(actual, ==, 0); /* No fabricated WDEV IRQ event. */
            actual = qtest_readl(s, PHY_MAC_CONTROL);
            qtest_writel(s, PHY_MAC_CONTROL,
                         actual & PHY_MAC_KEEP);
            expected = enabled ? seed & PHY_MAC_KEEP : 0;
            check_phy_ant_word(s, PHY_MAC_CONTROL, expected);
            actual = qtest_readl(s, 0x3ff20c20);
            g_assert_cmphex(actual, ==, 0); /* No fabricated WDEV IRQ event. */
            actual = qtest_readl(s, PHY_MAC_CONTROL);
            g_assert_cmphex(actual & PHY_MAC_KEEP, ==,
                            enabled ? seed & PHY_MAC_KEEP : 0);
            /* QTest does not expose MemTxResult. These check nonmutation. */
            qtest_writel(s, PHY_MAC_CONTROL, expected ^ PHY_MAC_CLEAR_BIT1);
            qtest_writel(s, PHY_MAC_CONTROL, expected ^ 1U);
            qtest_writel(s, PHY_MAC_CONTROL, expected ^ (1U << 24));
            qtest_writeb(s, PHY_MAC_CONTROL, 0);
            qtest_writew(s, PHY_MAC_CONTROL, 0);
            qtest_writel(s, PHY_MAC_CONTROL + 1, UINT32_MAX);
            check_phy_ant_word(s, PHY_MAC_CONTROL, expected);
            actual = qtest_readl(s, 0x3ff20c20);
            g_assert_cmphex(actual, ==, 0); /* No fabricated WDEV IRQ event. */
            actual = qtest_readb(s, PHY_MAC_CONTROL);
            g_assert_cmphex(actual, ==, 0);
            actual = qtest_readw(s, PHY_MAC_CONTROL);
            g_assert_cmphex(actual, ==, 0);
            actual = qtest_readl(s, PHY_MAC_CONTROL + 1);
            g_assert_cmphex(actual, ==, 0);
            actual = qtest_readl(s, RTC_PULSE_RESET_GUARD);
            g_assert_cmphex(actual, ==, PULSE_RESET_GUARD_VALUE);
            after = qtest_clock_step(s, 0);
            g_assert_cmpint(after, ==, before);
            gpio_reset(s);
            check_phy_ant_word(s, PHY_MAC_CONTROL, enabled ? seed : 0);
            qtest_quit(s);
        }
    }
}

static void test_phy_mac_control_property(void)
{
    for (int enabled = 0; enabled < 2; enabled++) {
        QTestState *s = qtest_initf(
            "-machine esp8266 -serial null -serial null "
            "-global driver=esp8266.phy-config,property=mac-phy-control-approx,value=%s "
            "-global driver=esp8266.phy-config,property=sdk-mac-phy-control,value=%u",
            enabled ? "on" : "off", PHY_MAC_FIXTURE);
        QDict *response;

        /* JSON %s is a string, so use actual booleans to test immutability. */
        if (enabled) {
            response = qtest_qmp(s, "{ 'execute': 'qom-set', 'arguments': {"
                "'path': '/machine/soc/phy-config',"
                "'property': 'mac-phy-control-approx', 'value': false } }");
        } else {
            response = qtest_qmp(s, "{ 'execute': 'qom-set', 'arguments': {"
                "'path': '/machine/soc/phy-config',"
                "'property': 'mac-phy-control-approx', 'value': true } }");
        }
        g_assert_true(qdict_haskey(response, "error"));
        qobject_unref(response);
        response = qtest_qmp(s, "{ 'execute': 'qom-set', 'arguments': {"
            "'path': '/machine/soc/phy-config',"
            "'property': 'sdk-mac-phy-control', 'value': 0 } }");
        g_assert_true(qdict_haskey(response, "error"));
        qobject_unref(response);
        bool retained = qtest_qom_get_bool(s, "/machine/soc/phy-config",
                                          "mac-phy-control-approx");
        uint32_t seed = qom_uint(s, "/machine/soc/phy-config", "sdk-mac-phy-control");
        g_assert_cmpint(retained, ==, enabled);
        g_assert_cmphex(seed, ==, PHY_MAC_FIXTURE);
        check_phy_ant_word(s, PHY_MAC_CONTROL,
                           enabled ? PHY_MAC_FIXTURE : 0);
        qtest_quit(s);
    }
}

static void test_phy_pbus_control(void)
{
    static const uint32_t seeds[] = { 0, 0xa5234566U, 1, UINT32_MAX };

    for (unsigned i = 0; i < ARRAY_SIZE(seeds); i++) {
        for (int enabled = 0; enabled < 2; enabled++) {
            QTestState *s = qtest_initf(
                "-machine esp8266 -serial null -serial null "
                "-global driver=esp8266.phy-config,property=pbus-control-approx,value=%s "
                "-global driver=esp8266.phy-config,property=sdk-pbus-control,value=%u "
                "-global driver=esp8266.phy-config,property=pbus-word-approx,value=on "
                "-global driver=esp8266.phy-config,property=sdk-pbus-word,value=%u",
                enabled ? "on" : "off", seeds[i], PHY_PBUS_STATUS_FIXTURE);
            uint32_t expected = enabled ? seeds[i] : 0;
            uint32_t actual;
            int64_t before = qtest_clock_step(s, 0);
            int64_t after;

            qtest_writel(s, RTC_PULSE_RESET_GUARD, PULSE_RESET_GUARD_VALUE);
            check_phy_ant_word(s, PHY_PBUS_CONTROL, expected);
            qtest_writel(s, PHY_PBUS_CONTROL, expected | PHY_PBUS_MODE_BIT);
            expected = enabled ? seeds[i] | PHY_PBUS_MODE_BIT : 0;
            check_phy_ant_word(s, PHY_PBUS_CONTROL, expected);
            qtest_writel(s, PHY_PBUS_CONTROL, expected);
            check_phy_ant_word(s, PHY_PBUS_CONTROL, expected);
            qtest_writel(s, PHY_PBUS_CONTROL, expected & ~PHY_PBUS_MODE_BIT);
            expected = enabled ? seeds[i] & ~PHY_PBUS_MODE_BIT : 0;
            check_phy_ant_word(s, PHY_PBUS_CONTROL, expected);
            /* Packed force commands and unrelated changes remain rejected. */
            qtest_writel(s, PHY_PBUS_CONTROL, expected ^ (1U << 1));
            qtest_writel(s, PHY_PBUS_CONTROL, expected ^ (1U << 5));
            qtest_writel(s, PHY_PBUS_CONTROL, expected ^ (1U << 31));
            qtest_writeb(s, PHY_PBUS_CONTROL, 0);
            qtest_writew(s, PHY_PBUS_CONTROL, 0);
            qtest_writel(s, PHY_PBUS_CONTROL + 1, UINT32_MAX);
            check_phy_ant_word(s, PHY_PBUS_CONTROL, expected);
            actual = qtest_readb(s, PHY_PBUS_CONTROL);
            g_assert_cmphex(actual, ==, 0);
            actual = qtest_readw(s, PHY_PBUS_CONTROL);
            g_assert_cmphex(actual, ==, 0);
            actual = qtest_readl(s, PHY_PBUS_CONTROL + 1);
            g_assert_cmphex(actual, ==, 0);
            actual = qtest_readl(s, PHY_PBUS_WORD);
            g_assert_cmphex(actual, ==, PHY_PBUS_STATUS_FIXTURE);
            actual = qtest_readl(s, 0x3ff20c20);
            g_assert_cmphex(actual, ==, 0);
            actual = qtest_readl(s, RTC_PULSE_RESET_GUARD);
            g_assert_cmphex(actual, ==, PULSE_RESET_GUARD_VALUE);
            after = qtest_clock_step(s, 0);
            g_assert_cmpint(after, ==, before);
            gpio_reset(s);
            check_phy_ant_word(s, PHY_PBUS_CONTROL, enabled ? seeds[i] : 0);
            actual = qtest_readl(s, PHY_PBUS_WORD);
            g_assert_cmphex(actual, ==, PHY_PBUS_STATUS_FIXTURE);
            qtest_quit(s);
        }
    }
}

static void test_phy_pbus_companion(void)
{
    for (unsigned flags = 0; flags < 4; flags++) {
        bool control = flags & 1;
        bool antenna = flags & 2;
        QTestState *s = qtest_initf(
            "-machine esp8266 -serial null -serial null "
            "-global driver=esp8266.phy-config,property=pbus-control-approx,value=%s "
            "-global driver=esp8266.phy-config,property=ant-init-approx,value=%s",
            control ? "on" : "off", antenna ? "on" : "off");
        uint32_t expected = antenna ? 0x800U : 0;
        uint32_t actual;

        qtest_writel(s, PHY_PBUS_COMPANION, 0x800);
        check_phy_ant_word(s, PHY_PBUS_COMPANION, expected);
        qtest_writel(s, PHY_PBUS_COMPANION, expected | PHY_PBUS_COMPANION_BIT);
        if (control && antenna) {
            expected |= PHY_PBUS_COMPANION_BIT;
        }
        check_phy_ant_word(s, PHY_PBUS_COMPANION, expected);
        /* No automatic mode-bit or clock/power handshake between the words. */
        check_phy_ant_word(s, PHY_PBUS_CONTROL, 0);
        qtest_writel(s, PHY_PBUS_CONTROL, PHY_PBUS_MODE_BIT);
        check_phy_ant_word(s, PHY_PBUS_COMPANION, expected);
        qtest_writel(s, PHY_PBUS_COMPANION, expected);
        check_phy_ant_word(s, PHY_PBUS_COMPANION, expected);
        qtest_writel(s, PHY_PBUS_COMPANION, expected ^ (1U << 11));
        qtest_writel(s, PHY_PBUS_COMPANION, expected ^ (1U << 24));
        qtest_writeb(s, PHY_PBUS_COMPANION, 0);
        qtest_writew(s, PHY_PBUS_COMPANION, 0);
        qtest_writel(s, PHY_PBUS_COMPANION + 1, UINT32_MAX);
        check_phy_ant_word(s, PHY_PBUS_COMPANION, expected);
        qtest_writel(s, PHY_PBUS_COMPANION, expected & ~PHY_PBUS_COMPANION_BIT);
        expected = antenna ? 0x800U : 0;
        check_phy_ant_word(s, PHY_PBUS_COMPANION, expected);
        qtest_writel(s, 0x60009b00, 1U << 23);
        qtest_writel(s, 0x60009b00, (1U << 23) | PHY_PBUS_COMPANION_BIT);
        actual = qtest_readl(s, 0x60009b00);
        g_assert_cmphex(actual, ==, antenna ? 1U << 23 : 0);
        qtest_writel(s, 0x60009a28, 2);
        qtest_writel(s, 0x60009a28, 2 | PHY_PBUS_COMPANION_BIT);
        actual = qtest_readl(s, 0x60009a28);
        g_assert_cmphex(actual, ==, antenna ? 2 : 0);
        actual = qtest_readl(s, 0x3ff20c20);
        g_assert_cmphex(actual, ==, 0);
        gpio_reset(s);
        check_phy_ant_word(s, PHY_PBUS_COMPANION, 0);
        check_phy_ant_word(s, PHY_PBUS_CONTROL, 0);
        qtest_quit(s);
    }
}

static void test_phy_pbus_control_property(void)
{
    QTestState *s = qtest_initf(
        "-machine esp8266 -serial null -serial null "
        "-global driver=esp8266.phy-config,property=pbus-control-approx,value=on "
        "-global driver=esp8266.phy-config,property=sdk-pbus-control,value=%u",
        PHY_PBUS_STATUS_FIXTURE);
    QDict *response = qtest_qmp(s, "{ 'execute': 'qom-set', 'arguments': {"
        "'path': '/machine/soc/phy-config',"
        "'property': 'pbus-control-approx', 'value': false } }");
    g_assert_true(qdict_haskey(response, "error"));
    qobject_unref(response);
    response = qtest_qmp(s, "{ 'execute': 'qom-set', 'arguments': {"
        "'path': '/machine/soc/phy-config',"
        "'property': 'sdk-pbus-control', 'value': 0 } }");
    g_assert_true(qdict_haskey(response, "error"));
    qobject_unref(response);
    bool retained = qtest_qom_get_bool(s, "/machine/soc/phy-config",
                                      "pbus-control-approx");
    uint32_t seed = qom_uint(s, "/machine/soc/phy-config", "sdk-pbus-control");
    g_assert_true(retained);
    g_assert_cmphex(seed, ==, PHY_PBUS_STATUS_FIXTURE);
    check_phy_ant_word(s, PHY_PBUS_CONTROL, PHY_PBUS_STATUS_FIXTURE);
    qtest_quit(s);
}

static void check_pbus_transfer_count(QTestState *s, uint64_t expected)
{
    uint64_t actual = qom_uint(s, "/machine/soc/phy-config",
                               "model-pbus-transfer-count");
    g_assert_cmpuint(actual, ==, expected);
}

static void test_phy_pbus_transfer_fields(void)
{
    /* Literal packets from the SDK packing equation, covering all 14 fields. */
    static const uint32_t packets[] = {
        0x4023, 0x8043, 0xc063, 0x8087, 0xc0a7, 0x80cb, 0xc0eb,
        0xc10f, 0x8133, 0xc153, 0x8177, 0xc197, 0xc1bb, 0xc1df,
    };
    static const uint32_t expected[] = {
        0xf8040403U, 0xf8100a06U, 0xf81c1009U, 0xf828160cU, 0xf9a81a0eU,
    };
    /* 32 SDK read selections alias 14 fields, including index12/index14. */
    static const struct { unsigned word, shift, value; } aliases[] = {
        {0,18,1}, {0,9,2}, {0,0,3}, {0,0,3},
        {0,0,3}, {1,18,4}, {1,9,5}, {1,9,5},
        {1,9,5}, {1,0,6}, {2,18,7}, {2,18,7},
        {1,0,6}, {2,18,7}, {2,9,8}, {2,9,8},
        {2,9,8}, {2,0,9}, {3,18,10}, {3,18,10},
        {3,18,10}, {3,9,11}, {3,0,12}, {3,0,12},
        {3,0,12}, {4,0,14}, {4,9,13}, {4,9,13},
        {4,0,14}, {4,9,13}, {4,0,14}, {4,0,14},
    };
    QTestState *s = qtest_initf(
        "-machine esp8266 -serial null -serial null "
        "-global driver=esp8266.phy-config,property=pbus-control-approx,value=on "
        "-global driver=esp8266.phy-config,property=pbus-word-approx,value=on "
        "-global driver=esp8266.phy-config,property=pbus-transfer-approx,value=on "
        "-global driver=esp8266.phy-config,property=sdk-pbus-control,value=1 "
        "-global driver=esp8266.phy-config,property=sdk-pbus-word,value=%u "
        "-global driver=esp8266.phy-config,property=sdk-pbus-read-word0,value=%u "
        "-global driver=esp8266.phy-config,property=sdk-pbus-read-word1,value=%u "
        "-global driver=esp8266.phy-config,property=sdk-pbus-read-word2,value=%u "
        "-global driver=esp8266.phy-config,property=sdk-pbus-read-word3,value=%u "
        "-global driver=esp8266.phy-config,property=sdk-pbus-read-word4,value=%u",
        PHY_PBUS_IDLE_STATUS, PHY_PBUS_DATA_RESERVED, PHY_PBUS_DATA_RESERVED,
        PHY_PBUS_DATA_RESERVED, PHY_PBUS_DATA_RESERVED, 0xf9a80000U);
    int64_t before = qtest_clock_step(s, 0);
    int64_t after;
    uint32_t actual;

    qtest_writel(s, RTC_PULSE_RESET_GUARD, PULSE_RESET_GUARD_VALUE);
    check_pbus_transfer_count(s, 0);
    for (unsigned i = 0; i < ARRAY_SIZE(packets); i++) {
        qtest_writel(s, PHY_PBUS_CONTROL, packets[i]);
        check_phy_ant_word(s, PHY_PBUS_CONTROL, packets[i]);
        check_pbus_transfer_count(s, i + 1);
        qtest_writel(s, PHY_PBUS_CONTROL, packets[i]);
        check_pbus_transfer_count(s, i + 1); /* High-strobe idempotence. */
        qtest_writel(s, PHY_PBUS_CONTROL, packets[i] ^ (1U << 5));
        check_phy_ant_word(s, PHY_PBUS_CONTROL, packets[i]);
        check_pbus_transfer_count(s, i + 1); /* No second rising edge. */
        qtest_writel(s, PHY_PBUS_CONTROL, packets[i] & ~2U);
        check_phy_ant_word(s, PHY_PBUS_CONTROL, packets[i] & ~2U);
        check_pbus_transfer_count(s, i + 1);
    }
    for (unsigned i = 0; i < ARRAY_SIZE(expected); i++) {
        check_phy_ant_word(s, PHY_PBUS_DATA_BASE + 4 * i, expected[i]);
    }
    for (unsigned i = 0; i < ARRAY_SIZE(aliases); i++) {
        actual = qtest_readl(s, PHY_PBUS_DATA_BASE + 4 * aliases[i].word);
        g_assert_cmphex((actual >> aliases[i].shift) & 0x1ff, ==, aliases[i].value);
    }
    actual = qtest_readl(s, PHY_PBUS_WORD);
    g_assert_cmphex(actual, ==, PHY_PBUS_IDLE_STATUS); /* No fabricated READY. */
    actual = qtest_readl(s, 0x3ff20c20);
    g_assert_cmphex(actual, ==, 0);
    actual = qtest_readl(s, RTC_PULSE_RESET_GUARD);
    g_assert_cmphex(actual, ==, PULSE_RESET_GUARD_VALUE);
    after = qtest_clock_step(s, 0);
    g_assert_cmpint(after, ==, before);
    gpio_reset(s);
    check_pbus_transfer_count(s, 0);
    check_phy_ant_word(s, PHY_PBUS_CONTROL, 1);
    for (unsigned i = 0; i < 5; i++) {
        check_phy_ant_word(s, PHY_PBUS_DATA_BASE + 4 * i,
                           i == 4 ? 0xf9a80000U : PHY_PBUS_DATA_RESERVED);
    }
    qtest_quit(s);
}

static void test_phy_pbus_transfer_rejections(void)
{
    for (int enabled = 0; enabled < 2; enabled++) {
        QTestState *s = qtest_initf(
            "-machine esp8266 -serial null -serial null "
            "-global driver=esp8266.phy-config,property=pbus-control-approx,value=on "
            "-global driver=esp8266.phy-config,property=pbus-word-approx,value=on "
            "-global driver=esp8266.phy-config,property=pbus-transfer-approx,value=%s "
            "-global driver=esp8266.phy-config,property=sdk-pbus-read-word0,value=%u",
            enabled ? "on" : "off", PHY_PBUS_DATA_RESERVED);
        uint32_t expected = enabled ? PHY_PBUS_DATA_RESERVED : 0;
        uint32_t actual;

        qtest_writel(s, PHY_PBUS_CONTROL, 0x4022); /* Mode0 rejects atomically. */
        check_phy_ant_word(s, PHY_PBUS_CONTROL, 0);
        check_phy_ant_word(s, PHY_PBUS_DATA_BASE, expected);
        check_pbus_transfer_count(s, 0);
        qtest_writel(s, PHY_PBUS_CONTROL, 1);
        qtest_writel(s, PHY_PBUS_CONTROL, 0x23); /* Selector0 unqualified. */
        qtest_writel(s, PHY_PBUS_CONTROL, 0x10023); /* Selector4 unqualified. */
        qtest_writel(s, PHY_PBUS_CONTROL, 0x80004023U); /* Upper-field change. */
        qtest_writeb(s, PHY_PBUS_CONTROL, 3);
        qtest_writew(s, PHY_PBUS_CONTROL, 0x4023);
        qtest_writel(s, PHY_PBUS_CONTROL + 1, 0x4023);
        check_phy_ant_word(s, PHY_PBUS_CONTROL, 1);
        check_phy_ant_word(s, PHY_PBUS_DATA_BASE, expected);
        check_pbus_transfer_count(s, 0);
        qtest_writel(s, PHY_PBUS_CONTROL, 0x4023);
        if (enabled) {
            expected |= 1U << 18;
        }
        check_phy_ant_word(s, PHY_PBUS_CONTROL, enabled ? 0x4023 : 1);
        check_pbus_transfer_count(s, enabled ? 1 : 0);
        qtest_writel(s, PHY_PBUS_DATA_BASE, UINT32_MAX);
        qtest_writeb(s, PHY_PBUS_DATA_BASE, 0);
        qtest_writew(s, PHY_PBUS_DATA_BASE, 0);
        qtest_writel(s, PHY_PBUS_DATA_BASE + 1, 0);
        check_phy_ant_word(s, PHY_PBUS_DATA_BASE, expected);
        actual = qtest_readb(s, PHY_PBUS_DATA_BASE);
        g_assert_cmphex(actual, ==, 0);
        actual = qtest_readw(s, PHY_PBUS_DATA_BASE);
        g_assert_cmphex(actual, ==, 0);
        actual = qtest_readl(s, PHY_PBUS_DATA_BASE + 1);
        g_assert_cmphex(actual, ==, 0);
        check_pbus_transfer_count(s, enabled ? 1 : 0);
        qtest_quit(s);
    }
}

static void test_phy_pbus_transfer_properties(void)
{
    QTestState *s = qtest_init(
        "-machine esp8266 -serial null -serial null "
        "-global driver=esp8266.phy-config,property=pbus-control-approx,value=on "
        "-global driver=esp8266.phy-config,property=pbus-word-approx,value=on "
        "-global driver=esp8266.phy-config,property=pbus-transfer-approx,value=on");
    QDict *response = qtest_qmp(s, "{ 'execute': 'qom-set', 'arguments': {"
        "'path': '/machine/soc/phy-config',"
        "'property': 'pbus-transfer-approx', 'value': false } }");
    g_assert_true(qdict_haskey(response, "error"));
    qobject_unref(response);
    for (unsigned i = 0; i < 5; i++) {
        g_autofree char *property = g_strdup_printf("sdk-pbus-read-word%u", i);
        response = qtest_qmp(s, "{ 'execute': 'qom-set', 'arguments': {"
            "'path': '/machine/soc/phy-config', 'property': %s, 'value': 1 } }",
            property);
        g_assert_true(qdict_haskey(response, "error"));
        qobject_unref(response);
        check_phy_ant_word(s, PHY_PBUS_DATA_BASE + 4 * i, 0);
    }
    response = qtest_qmp(s, "{ 'execute': 'qom-set', 'arguments': {"
        "'path': '/machine/soc/phy-config',"
        "'property': 'model-pbus-transfer-count', 'value': 1 } }");
    g_assert_true(qdict_haskey(response, "error"));
    qobject_unref(response);
    check_pbus_transfer_count(s, 0);
    qtest_quit(s);
}

static QTestState *start_phy_dig_rx(bool enabled, uint32_t control,
                                  uint32_t toggle)
{
    return qtest_initf(
        "-machine esp8266 -serial null -serial null "
        "-global driver=esp8266.phy-config,property=dig-rx-control-approx,value=%s "
        "-global driver=esp8266.phy-config,property=sdk-dig-rx-control,value=%u "
        "-global driver=esp8266.phy-config,property=sdk-dig-rx-toggle,value=%u",
        enabled ? "on" : "off", control, toggle);
}

static void test_phy_dig_rx_words(void)
{
    static const uint32_t controls[] = { 0, PHY_DIG_RX_CONTROL_FIXTURE,
                                       UINT32_MAX };
    static const uint32_t toggles[] = { 1, PHY_DIG_RX_TOGGLE_FIXTURE,
                                      UINT32_MAX };
    static const uint32_t addresses[] = { PHY_DIG_RX_CONTROL, PHY_DIG_RX_TOGGLE };
    static const uint32_t masks[] = { PHY_DIG_RX_CONTROL_BIT,
                                    PHY_DIG_RX_TOGGLE_BIT };

    for (unsigned n = 0; n < ARRAY_SIZE(controls); n++) {
        for (int enabled = 0; enabled < 2; enabled++) {
            QTestState *s = start_phy_dig_rx(enabled, controls[n], toggles[n]);
            uint32_t seeds[] = { controls[n], toggles[n] };
            int64_t before = qtest_clock_step(s, 0);

            for (unsigned i = 0; i < ARRAY_SIZE(addresses); i++) {
                uint32_t expected = enabled ? seeds[i] : 0;
                uint32_t actual;

                check_phy_ant_word(s, addresses[i], expected);
                qtest_writel(s, addresses[i], seeds[i]); /* Idempotent readback. */
                check_phy_ant_word(s, addresses[i], expected);
                qtest_writel(s, addresses[i], seeds[i] ^ masks[i]);
                check_phy_ant_word(s, addresses[i], enabled ? seeds[i] ^ masks[i] : 0);
                qtest_writel(s, addresses[i], seeds[i]); /* Saved-word restore. */
                check_phy_ant_word(s, addresses[i], expected);
                for (unsigned bit = 0; bit < 32; bit++) {
                    if ((1U << bit) != masks[i]) {
                        qtest_writel(s, addresses[i], seeds[i] ^ (1U << bit));
                        check_phy_ant_word(s, addresses[i], expected);
                    }
                }
                qtest_writeb(s, addresses[i], 0);
                qtest_writew(s, addresses[i], 0);
                qtest_writel(s, addresses[i] + 1, 0);
                check_phy_ant_word(s, addresses[i], expected);
                actual = qtest_readb(s, addresses[i]);
                g_assert_cmphex(actual, ==, 0);
                actual = qtest_readw(s, addresses[i]);
                g_assert_cmphex(actual, ==, 0);
                actual = qtest_readl(s, addresses[i] + 1);
                g_assert_cmphex(actual, ==, 0);
                /* No automatic coupling to the companion or other RX word. */
                check_phy_ant_word(s, addresses[1 - i], enabled ? seeds[1 - i] : 0);
                check_phy_ant_word(s, PHY_PBUS_COMPANION, 0);
            }
            int64_t after = qtest_clock_step(s, 0);
            uint32_t reset = qtest_readl(s, 0x3ff00014);
            uint32_t clock = qom_uint(s, "/machine/soc/sar", "clock-profile");

            g_assert_cmpint(after, ==, before);
            g_assert_cmphex(reset, ==, 0);
            g_assert_cmphex(clock, ==, 0);
            qtest_quit(s);
        }
    }
}

static void test_phy_dig_rx_sequence(void)
{
    QTestState *s = qtest_initf(
        "-machine esp8266 -serial null -serial null "
        "-global driver=esp8266.phy-config,property=dig-rx-control-approx,value=on "
        "-global driver=esp8266.phy-config,property=sdk-dig-rx-control,value=%u "
        "-global driver=esp8266.phy-config,property=sdk-dig-rx-toggle,value=%u "
        "-global driver=esp8266.phy-config,property=ant-init-approx,value=on "
        "-global driver=esp8266.phy-config,property=pbus-control-approx,value=on",
        PHY_DIG_RX_CONTROL_FIXTURE, PHY_DIG_RX_TOGGLE_FIXTURE);
    uint32_t saved, value;

    qtest_writel(s, PHY_PBUS_COMPANION, PHY_ANT_FIELD_VALUE);
    /* Exact SDK stop order: save, companion bit27 set, control bit19 clear. */
    saved = qtest_readl(s, PHY_DIG_RX_CONTROL);
    value = qtest_readl(s, PHY_PBUS_COMPANION);
    qtest_writel(s, PHY_PBUS_COMPANION, value | PHY_PBUS_COMPANION_BIT);
    value = qtest_readl(s, PHY_DIG_RX_CONTROL);
    qtest_writel(s, PHY_DIG_RX_CONTROL, value & ~PHY_DIG_RX_CONTROL_BIT);
    g_assert_cmphex(saved, ==, PHY_DIG_RX_CONTROL_FIXTURE);
    check_phy_ant_word(s, PHY_DIG_RX_CONTROL, saved & ~PHY_DIG_RX_CONTROL_BIT);
    check_phy_ant_word(s, PHY_PBUS_COMPANION,
                       PHY_ANT_FIELD_VALUE | PHY_PBUS_COMPANION_BIT);
    check_phy_ant_word(s, PHY_DIG_RX_TOGGLE, PHY_DIG_RX_TOGGLE_FIXTURE);
    /* SDK start: companion clear, explicit software pulse, saved word restore. */
    value = qtest_readl(s, PHY_PBUS_COMPANION);
    qtest_writel(s, PHY_PBUS_COMPANION, value & ~PHY_PBUS_COMPANION_BIT);
    value = qtest_readl(s, PHY_DIG_RX_TOGGLE);
    qtest_writel(s, PHY_DIG_RX_TOGGLE, value | PHY_DIG_RX_TOGGLE_BIT);
    check_phy_ant_word(s, PHY_DIG_RX_TOGGLE,
                       PHY_DIG_RX_TOGGLE_FIXTURE | PHY_DIG_RX_TOGGLE_BIT);
    value = qtest_readl(s, PHY_DIG_RX_TOGGLE);
    qtest_writel(s, PHY_DIG_RX_TOGGLE, value & ~PHY_DIG_RX_TOGGLE_BIT);
    qtest_writel(s, PHY_DIG_RX_CONTROL, saved);
    check_phy_ant_word(s, PHY_DIG_RX_CONTROL, saved);
    check_phy_ant_word(s, PHY_DIG_RX_TOGGLE, PHY_DIG_RX_TOGGLE_FIXTURE);
    check_phy_ant_word(s, PHY_PBUS_COMPANION, PHY_ANT_FIELD_VALUE);
    qtest_quit(s);
}

static void test_phy_dig_rx_properties_reset(void)
{
    static const char *const properties[] = { "sdk-dig-rx-control",
                                             "sdk-dig-rx-toggle" };

    for (int enabled = 0; enabled < 2; enabled++) {
        QTestState *s = start_phy_dig_rx(enabled, PHY_DIG_RX_CONTROL_FIXTURE,
                                       PHY_DIG_RX_TOGGLE_FIXTURE);
        QDict *response;

        if (enabled) {
            response = qtest_qmp(s, "{ 'execute': 'qom-set', 'arguments': {"
                "'path': '/machine/soc/phy-config',"
                "'property': 'dig-rx-control-approx', 'value': false } }");
        } else {
            response = qtest_qmp(s, "{ 'execute': 'qom-set', 'arguments': {"
                "'path': '/machine/soc/phy-config',"
                "'property': 'dig-rx-control-approx', 'value': true } }");
        }

        g_assert_true(qdict_haskey(response, "error"));
        qobject_unref(response);
        for (unsigned i = 0; i < ARRAY_SIZE(properties); i++) {
            response = qtest_qmp(s, "{ 'execute': 'qom-set', 'arguments': {"
                "'path': '/machine/soc/phy-config', 'property': %s, 'value': 0 } }",
                properties[i]);
            g_assert_true(qdict_haskey(response, "error"));
            qobject_unref(response);
        }
        bool retained = qtest_qom_get_bool(s, "/machine/soc/phy-config",
                                          "dig-rx-control-approx");
        uint32_t control = qom_uint(s, "/machine/soc/phy-config", properties[0]);
        uint32_t toggle = qom_uint(s, "/machine/soc/phy-config", properties[1]);

        g_assert_cmpint(retained, ==, enabled);
        g_assert_cmphex(control, ==, PHY_DIG_RX_CONTROL_FIXTURE);
        g_assert_cmphex(toggle, ==, PHY_DIG_RX_TOGGLE_FIXTURE);
        qtest_writel(s, PHY_DIG_RX_CONTROL, control & ~PHY_DIG_RX_CONTROL_BIT);
        qtest_writel(s, PHY_DIG_RX_TOGGLE, toggle | PHY_DIG_RX_TOGGLE_BIT);
        gpio_reset(s);
        check_phy_ant_word(s, PHY_DIG_RX_CONTROL, enabled ? control : 0);
        check_phy_ant_word(s, PHY_DIG_RX_TOGGLE, enabled ? toggle : 0);
        qtest_quit(s);
    }
}

#define PHY_RF_CHANNEL_CONTROL 0x600005c8U
#define PHY_RF_CHANNEL_CONTROL_FIELD 0x00f00000U
#define PHY_RF_CHANNEL_CONTROL_FIXTURE 0xa0501234U /* Synthetic caller input. */

static QTestState *start_phy_rf_channel_control(bool enabled, uint32_t seed)
{
    return qtest_initf(
        "-machine esp8266 -serial null -serial null "
        "-global driver=esp8266.phy-config,property=rf-channel-control-approx,value=%s "
        "-global driver=esp8266.phy-config,property=sdk-rf-channel-control,value=%u",
        enabled ? "on" : "off", seed);
}

static void test_phy_rf_channel_control_words(void)
{
    static const uint32_t seeds[] = { 0, UINT32_MAX,
                                      PHY_RF_CHANNEL_CONTROL_FIXTURE };

    for (unsigned enabled = 0; enabled < 2; enabled++) {
        for (unsigned i = 0; i < ARRAY_SIZE(seeds); i++) {
            QTestState *s = start_phy_rf_channel_control(enabled, seeds[i]);
            uint32_t expected = enabled ? seeds[i] : 0;
            uint32_t value;

            check_phy_ant_word(s, PHY_RF_CHANNEL_CONTROL, expected);
            value = qtest_readl(s, PHY_RF_CHANNEL_CONTROL);
            qtest_writel(s, PHY_RF_CHANNEL_CONTROL,
                         value | PHY_RF_CHANNEL_CONTROL_FIELD);
            expected = enabled ? seeds[i] | PHY_RF_CHANNEL_CONTROL_FIELD : 0;
            check_phy_ant_word(s, PHY_RF_CHANNEL_CONTROL, expected);
            value = qtest_readl(s, PHY_RF_CHANNEL_CONTROL);
            qtest_writel(s, PHY_RF_CHANNEL_CONTROL,
                         value & ~PHY_RF_CHANNEL_CONTROL_FIELD);
            expected = enabled ? seeds[i] & ~PHY_RF_CHANNEL_CONTROL_FIELD : 0;
            check_phy_ant_word(s, PHY_RF_CHANNEL_CONTROL, expected);
            qtest_writel(s, PHY_RF_CHANNEL_CONTROL, expected); /* Idempotent. */
            check_phy_ant_word(s, PHY_RF_CHANNEL_CONTROL, expected);
            qtest_quit(s);
        }
    }
}

static void test_phy_rf_channel_control_reject_isolation(void)
{
    QTestState *s = start_phy_rf_channel_control(true, PHY_RF_CHANNEL_CONTROL_FIXTURE);
    uint32_t cleared = PHY_RF_CHANNEL_CONTROL_FIXTURE & ~PHY_RF_CHANNEL_CONTROL_FIELD;
    uint32_t actual;
    int64_t before, after;

    qtest_writel(s, PHY_RF_CHANNEL_CONTROL, cleared);
    before = qtest_clock_step(s, 0);
    for (unsigned bit = 0; bit < 32; bit++) {
        /* Individual field-bit changes and all surrounding fields are outside
         * the narrow paired SDK set-all/clear-all write contract. */
        qtest_writel(s, PHY_RF_CHANNEL_CONTROL, cleared ^ (1U << bit));
        check_phy_ant_word(s, PHY_RF_CHANNEL_CONTROL, cleared);
    }
    qtest_writeb(s, PHY_RF_CHANNEL_CONTROL, 0);
    qtest_writew(s, PHY_RF_CHANNEL_CONTROL, 0);
    qtest_writel(s, PHY_RF_CHANNEL_CONTROL + 1, UINT32_MAX);
    check_phy_ant_word(s, PHY_RF_CHANNEL_CONTROL, cleared);
    actual = qtest_readb(s, PHY_RF_CHANNEL_CONTROL);
    g_assert_cmphex(actual, ==, 0);
    actual = qtest_readw(s, PHY_RF_CHANNEL_CONTROL);
    g_assert_cmphex(actual, ==, 0);
    actual = qtest_readl(s, PHY_RF_CHANNEL_CONTROL + 1);
    g_assert_cmphex(actual, ==, 0);
    after = qtest_clock_step(s, 0);
    g_assert_cmpint(before, ==, after);
    actual = qtest_readl(s, 0x3ff00014);
    g_assert_cmphex(actual, ==, 0);
    actual = qom_uint(s, "/machine/soc/sar", "clock-profile");
    g_assert_cmphex(actual, ==, 0);
    check_phy_ant_word(s, PHY_PBUS_CONTROL, 0);
    check_phy_ant_word(s, PHY_PBUS_COMPANION, 0);
    check_phy_ant_word(s, PHY_DIG_RX_CONTROL, 0);
    check_phy_ant_word(s, PHY_DIG_RX_TOGGLE, 0);
    qtest_quit(s);
}

static void test_phy_rf_channel_control_properties_reset(void)
{
    for (unsigned enabled = 0; enabled < 2; enabled++) {
        QTestState *s = start_phy_rf_channel_control(enabled, PHY_RF_CHANNEL_CONTROL_FIXTURE);
        QDict *response;
        uint32_t actual;
        bool retained;

        response = qtest_qmp(s, "{ 'execute': 'qom-set', 'arguments': {"
            "'path': '/machine/soc/phy-config', 'property': 'rf-channel-control-approx',"
            "'value': %s } }", enabled ? "false" : "true");
        g_assert_true(qdict_haskey(response, "error"));
        qobject_unref(response);
        response = qtest_qmp(s, "{ 'execute': 'qom-set', 'arguments': {"
            "'path': '/machine/soc/phy-config', 'property': 'sdk-rf-channel-control',"
            "'value': 0 } }");
        g_assert_true(qdict_haskey(response, "error"));
        qobject_unref(response);
        retained = qtest_qom_get_bool(s, "/machine/soc/phy-config", "rf-channel-control-approx");
        actual = qom_uint(s, "/machine/soc/phy-config", "sdk-rf-channel-control");
        g_assert_cmpint(retained, ==, enabled);
        g_assert_cmphex(actual, ==, PHY_RF_CHANNEL_CONTROL_FIXTURE);
        qtest_writel(s, PHY_RF_CHANNEL_CONTROL,
                     PHY_RF_CHANNEL_CONTROL_FIXTURE | PHY_RF_CHANNEL_CONTROL_FIELD);
        gpio_reset(s);
        check_phy_ant_word(s, PHY_RF_CHANNEL_CONTROL,
                           enabled ? PHY_RF_CHANNEL_CONTROL_FIXTURE : 0);
        qtest_quit(s);
    }
}

#define ANALOG_RFPLL_RESET_REGISTER 1
#define ANALOG_RFPLL_RESET_SEQUENCE_BYTE 0xf3
#define ANALOG_RFPLL_RESET_COMMAND (ANALOG_WRITE | \
    (ANALOG_RFPLL_RESET_SEQUENCE_BYTE << 16) | \
    (ANALOG_RFPLL_RESET_REGISTER << 8) | ANALOG_SDM_BLOCK)

static QTestState *start_analog_pll_reset(void)
{
    return qtest_init("-machine esp8266,rtc-power-approx=on "
        "-global driver=esp8266.sar,property=rf-i2c-host1-approx,value=on "
        "-global driver=esp8266.sar,property=rf-i2c-channel-approx,value=on "
        "-global driver=esp8266.sar,property=rf-i2c-pll-reset-approx,value=on "
        "-serial null -serial null");
}

static void test_sar_pll_reset_gates(void)
{
    for (unsigned flags = 0; flags < 16; flags++) {
        QTestState *s = qtest_initf(
            "-machine esp8266,rtc-power-approx=%s "
            "-global driver=esp8266.sar,property=rf-i2c-host1-approx,value=%s "
            "-global driver=esp8266.sar,property=rf-i2c-channel-approx,value=%s "
            "-global driver=esp8266.sar,property=rf-i2c-pll-reset-approx,value=%s "
            "-serial null -serial null",
            flags & 1 ? "on" : "off", flags & 2 ? "on" : "off",
            flags & 4 ? "on" : "off", flags & 8 ? "on" : "off");
        uint32_t value;

        qtest_writel(s, ANALOG0, ANALOG_RFPLL_RESET_COMMAND);
        qtest_clock_step(s, ANALOG_NS);
        value = qtest_readl(s, ANALOG0);
        g_assert_cmphex(value, ==, flags == 15 ? ANALOG_RFPLL_RESET_COMMAND : 0);
        value = qom_uint(s, "/machine/soc/sar", "i2c-completions");
        g_assert_cmpuint(value, ==, flags == 15 ? 1 : 0);
        value = qom_uint(s, "/machine/soc/sar", "model-host1-completions");
        g_assert_cmpuint(value, ==, 0);
        qtest_quit(s);
    }
}

static void test_sar_pll_reset_command_isolation(void)
{
    static const uint32_t rejected[] = {
        (ANALOG_RFPLL_RESET_REGISTER << 8) | ANALOG_SDM_BLOCK,
        ANALOG_RFPLL_RESET_COMMAND ^ (1 << 16),
        ANALOG_RFPLL_RESET_COMMAND ^ (4 << 16),
        ANALOG_RFPLL_RESET_COMMAND | ANALOG_BUSY,
        ANALOG_RFPLL_RESET_COMMAND | 0x80000000,
    };
    QTestState *s = start_analog_pll_reset();
    uint32_t value, before;

    qtest_writel(s, ANALOG0, ANALOG_WRITE | 0x440f77);
    /* Same bus: the new byte cannot replace a pending legacy command. */
    qtest_writel(s, ANALOG0, ANALOG_RFPLL_RESET_COMMAND);
    qtest_clock_step(s, ANALOG_NS);
    value = channel_read_byte(s, ANALOG0, 0x0f77);
    g_assert_cmphex(value, ==, 0x44);
    qtest_writel(s, ANALOG0, ANALOG_WRITE | 0x350363);
    qtest_clock_step(s, ANALOG_NS);
    qtest_writel(s, ANALOG1, ANALOG_WRITE | 0xa50a62);
    qtest_clock_step(s, ANALOG_NS);
    qtest_writel(s, ANALOG0, ANALOG_RFPLL_RESET_COMMAND);
    qtest_clock_step(s, ANALOG_NS - 1);
    value = qtest_readl(s, ANALOG0);
    g_assert_cmphex(value, ==, ANALOG_RFPLL_RESET_COMMAND | ANALOG_BUSY);
    qtest_writel(s, ANALOG0, ANALOG_WRITE | 0xcc0f77);
    qtest_clock_step(s, 1);
    value = qtest_readl(s, ANALOG0);
    g_assert_cmphex(value, ==, ANALOG_RFPLL_RESET_COMMAND);
    before = qom_uint(s, "/machine/soc/sar", "i2c-completions");
    for (unsigned i = 0; i < ARRAY_SIZE(rejected); ++i) {
        qtest_writel(s, ANALOG0, rejected[i]);
    }
    qtest_writeb(s, ANALOG0, ANALOG_SDM_BLOCK);
    qtest_writew(s, ANALOG0, ANALOG_SDM_BLOCK);
    qtest_writel(s, ANALOG0 + 1, ANALOG_RFPLL_RESET_COMMAND);
    qtest_writel(s, ANALOG1, ANALOG_RFPLL_RESET_COMMAND);
    qtest_writel(s, ANALOG2, ANALOG_RFPLL_RESET_COMMAND);
    qtest_writel(s, ANALOG4, ANALOG_RFPLL_RESET_COMMAND);
    qtest_clock_step(s, 2 * ANALOG_NS);
    value = qom_uint(s, "/machine/soc/sar", "i2c-completions");
    g_assert_cmpuint(value, ==, before);
    value = qtest_readl(s, ANALOG0);
    g_assert_cmphex(value, ==, ANALOG_RFPLL_RESET_COMMAND);
    value = channel_read_byte(s, ANALOG0, 0x0f77);
    g_assert_cmphex(value, ==, 0x44);
    value = channel_read_byte(s, ANALOG0, 0x0363);
    g_assert_cmphex(value, ==, 0x35);
    value = channel_read_byte(s, ANALOG1, 0x0a62);
    g_assert_cmphex(value, ==, 0xa5);
    value = qtest_readl(s, 0x3ff00014);
    g_assert_cmphex(value, ==, 0);
    value = qom_uint(s, "/machine/soc/sar", "clock-profile");
    g_assert_cmphex(value, ==, 0);
    qtest_quit(s);
}

static void test_sar_pll_reset_properties_cancel(void)
{
    QTestState *s = start_analog_pll_reset();
    QDict *response;
    uint32_t value;
    bool enabled;

    response = qtest_qmp(s, "{ 'execute': 'qom-set', 'arguments': {"
        "'path': '/machine/soc/sar', 'property': 'rf-i2c-pll-reset-approx', 'value': false } }");
    g_assert_true(qdict_haskey(response, "error"));
    qobject_unref(response);
    enabled = qtest_qom_get_bool(s, "/machine/soc/sar", "rf-i2c-pll-reset-approx");
    g_assert_true(enabled);
    qtest_writel(s, ANALOG0, ANALOG_RFPLL_RESET_COMMAND);
    gpio_reset(s);
    qtest_clock_step(s, 2 * ANALOG_NS);
    value = qtest_readl(s, ANALOG0);
    g_assert_cmphex(value, ==, 0);
    value = qom_uint(s, "/machine/soc/sar", "i2c-completions");
    g_assert_cmpuint(value, ==, 0);
    enabled = qtest_qom_get_bool(s, "/machine/soc/sar", "rf-i2c-pll-reset-approx");
    g_assert_true(enabled);
    qtest_writel(s, ANALOG0, ANALOG_RFPLL_RESET_COMMAND);
    qtest_clock_step(s, ANALOG_NS);
    value = qtest_readl(s, ANALOG0);
    g_assert_cmphex(value, ==, ANALOG_RFPLL_RESET_COMMAND);
    qtest_quit(s);
}

int main(int argc, char **argv)
{
    g_test_init(&argc, &argv, NULL);
    qtest_add_func("/esp8266/sar/pll-reset-gates", test_sar_pll_reset_gates);
    qtest_add_func("/esp8266/sar/pll-reset-isolation", test_sar_pll_reset_command_isolation);
    qtest_add_func("/esp8266/sar/pll-reset-properties", test_sar_pll_reset_properties_cancel);
    qtest_add_func("/esp8266/phy/rf-channel-control-words", test_phy_rf_channel_control_words);
    qtest_add_func("/esp8266/phy/rf-channel-control-reject", test_phy_rf_channel_control_reject_isolation);
    qtest_add_func("/esp8266/phy/rf-channel-control-properties", test_phy_rf_channel_control_properties_reset);
    qtest_add_func("/esp8266/sar/channel-gates", test_sar_channel_gates);
    qtest_add_func("/esp8266/sar/channel-banks-busy", test_sar_channel_banks_busy);
    qtest_add_func("/esp8266/sar/channel-reject-reset", test_sar_channel_reject_reset);
    qtest_add_func("/esp8266/phy/dig-rx-words", test_phy_dig_rx_words);
    qtest_add_func("/esp8266/phy/dig-rx-sequence", test_phy_dig_rx_sequence);
    qtest_add_func("/esp8266/phy/dig-rx-properties-reset", test_phy_dig_rx_properties_reset);
    qtest_add_func("/esp8266/phy/pbus-transfer-fields", test_phy_pbus_transfer_fields);
    qtest_add_func("/esp8266/phy/pbus-transfer-rejections", test_phy_pbus_transfer_rejections);
    qtest_add_func("/esp8266/phy/pbus-transfer-properties", test_phy_pbus_transfer_properties);
    qtest_add_func("/esp8266/phy/pbus-control", test_phy_pbus_control);
    qtest_add_func("/esp8266/phy/pbus-companion", test_phy_pbus_companion);
    qtest_add_func("/esp8266/phy/pbus-control-property", test_phy_pbus_control_property);
    qtest_add_func("/esp8266/phy/mac-control", test_phy_mac_control);
    qtest_add_func("/esp8266/phy/mac-control-property", test_phy_mac_control_property);
    qtest_add_func("/esp8266/phy/rf-init-field", test_phy_rf_init_field);
    qtest_add_func("/esp8266/phy/rf-init-field-property", test_phy_rf_field_property);
    qtest_add_func("/esp8266/phy/pbus-word", test_phy_pbus_word);
    qtest_add_func("/esp8266/phy/pbus-word-property", test_phy_pbus_property);
    qtest_add_func("/esp8266/uart/fifo-reset", test_uart);
    qtest_add_func("/esp8266/uart/byte-fifo-console", test_uart_byte_fifo);
    qtest_add_func("/esp8266/uart/diagnostic-timestamps", test_uart_timestamps);
    qtest_add_func("/esp8266/uart/shared-irq", test_shared_irq);
    qtest_add_func("/esp8266/memory", test_memory);
    qtest_add_func("/esp8266/cache/banks-readonly-reset", test_cache);
    qtest_add_func("/esp8266/cache/flush-request-completion", test_cache_flush);
    qtest_add_func("/esp8266/cache/iram-bank-allocation",
                   test_cache_allocation);
    qtest_add_func("/esp8266/iomux/config-select-reset", test_iomux);
    qtest_add_func("/esp8266/gpio/pads-straps-reset", test_gpio_pads_straps);
    qtest_add_func("/esp8266/gpio/edge-level-interrupts", test_gpio_interrupts);
    qtest_add_func("/esp8266/rtc/status-store-reset", test_rtc_status_store);
    qtest_add_func("/esp8266/rtc/control-subset", test_rtc_control_subset);
    qtest_add_func("/esp8266/rtc/ram-retention", test_rtc_ram);
    qtest_add_func("/esp8266/rtc/interrupt-bindings-retention",
                   test_rtc_interrupts);
    qtest_add_func("/esp8266/rtc/counter-clock-wrap-reset", test_rtc_counter);
    qtest_add_func("/esp8266/rtc/timed-alarm", test_rtc_alarm);
    qtest_add_func("/esp8266/rtc/gpio16-pads-retention", test_rtc_gpio16);
    qtest_add_func("/esp8266/rtc/power-approx-profiles",
                   test_rtc_power_profiles);
    qtest_add_func("/esp8266/rtc/power-approx-timed-request",
                   test_rtc_power_timed_request);
    qtest_add_func("/esp8266/rtc/clock-approx-profiles",
                   test_rtc_clock_profiles);
    qtest_add_func("/esp8266/rtc/rf-init-clock-profile",
                   test_rtc_rf_init_clock_profile);
    qtest_add_func("/esp8266/rtc/clock-approx-restoration",
                   test_rtc_clock_restore);
    qtest_add_func("/esp8266/gpio/wake-levels", test_gpio_wake_levels);
    qtest_add_func("/esp8266/rtc/gpio-wake-route", test_rtc_gpio_wake);
    qtest_add_func("/esp8266/rtc/gpio-wake-restoration", test_rtc_gpio_restore);
    qtest_add_func("/esp8266/rtc/analog-approx-profiles",
                   test_rtc_analog_profiles);
    qtest_add_func("/esp8266/rtc/prepared-alarm", test_rtc_prepared_alarm);
    qtest_add_func("/esp8266/rtc/prepared-restore", test_rtc_prepared_restore);
    qtest_add_func("/esp8266/rtc/prepared-reprogram",
                   test_rtc_prepared_reprogram);
    qtest_add_func("/esp8266/dport/nmi-mask-reset", test_dport_nmi);
    qtest_add_func("/esp8266/wdev/counter-clock-reset", test_wdev_counter);
    qtest_add_func("/esp8266/wdev/timer-nmi-gates", test_wdev_timer_irq);
    qtest_add_func("/esp8266/wdev/timer-reprogram", test_wdev_timer_reprogram);
    qtest_add_func("/esp8266/wdev/timer-wrap-access",
                   test_wdev_timer_wrap_access);
    qtest_add_func("/esp8266/wdev/random-reset-isolation", test_wdev_random);
    qtest_add_func("/esp8266/dport/edge-gates-reset", test_dport_edge);
    qtest_add_func("/esp8266/dport/cpu-clock-reset", test_dport_clock);
    qtest_add_func("/esp8266/wdt/feed-gate-deadlines", test_wdt_feed_gate);
    qtest_add_func("/esp8266/dport/restart-registers",
                   test_dport_restart_registers);
    qtest_add_func("/esp8266/wdt/clock-gate-remainder", test_wdt_clock_gate);
    qtest_add_func("/esp8266/wdt/gated-feed-disable",
                   test_wdt_gated_feed_disable);
    qtest_add_func("/esp8266/wdt/reset-retention-policy",
                   test_wdt_reset_retention);
    qtest_add_func("/esp8266/spi/flash-read-status-reset", test_spi_flash);
    qtest_add_func("/esp8266/spi/readonly-user", test_spi_readonly_user);
    qtest_add_func("/esp8266/spi/writable-dedicated-cache",
                   test_spi_writable_dedicated);
    qtest_add_func("/esp8266/spi/writable-user-frames", test_spi_writable_user);
    qtest_add_func("/esp8266/spi/shared-irq", test_spi_shared_irq);
    qtest_add_func("/esp8266/sar/observed-clear", test_sar_observed_clear);
    qtest_add_func("/esp8266/sar/clock-approx", test_sar_clock_approx);
    qtest_add_func("/esp8266/sar/bbpll-restart-profile",
                   test_sar_bbpll_restart_profile);
    qtest_add_func("/esp8266/sar/restart-pulse", test_sar_restart_pulse);
    qtest_add_func("/esp8266/sar/bb-evm-pulse", test_sar_bb_evm_pulse);
    qtest_add_func("/esp8266/sar/i2c-transfer", test_sar_i2c_transfer);
    qtest_add_func("/esp8266/sar/i2c-reject", test_sar_i2c_reject);
    qtest_add_func("/esp8266/sar/i2c-reset", test_sar_i2c_reset);
    qtest_add_func("/esp8266/sar/i2c-host1-gates", test_sar_i2c_host1_gates);
    qtest_add_func("/esp8266/sar/i2c-host1-transfer", test_sar_i2c_host1_transfer);
    qtest_add_func("/esp8266/sar/i2c-host1-reject-reset",
                   test_sar_i2c_host1_reject_reset);
    qtest_add_func("/esp8266/spi/read-modes-qe", test_spi_read_modes);
    qtest_add_func("/esp8266/spi/status-width-read-matrix",
                   test_spi_status_read_matrix);
    qtest_add_func("/esp8266/efuse/identity-reset-readonly",
                    test_efuse_identity);
    qtest_add_func("/esp8266/phy/config-word-reset", test_phy_config);
    qtest_add_func("/esp8266/phy/sdk-bb-sample-input",
                   test_phy_bb_sample_input);
    qtest_add_func("/esp8266/phy/sdk-bb-sample-limits",
                   test_phy_bb_sample_limits);
    qtest_add_func("/esp8266/phy/ant-init-latches", test_phy_ant_init_latches);
    qtest_add_func("/esp8266/phy/ant-init-property",
                   test_phy_ant_init_property);
    qtest_add_func("/esp8266/phy/rf-init-word", test_phy_rf_init_word);
    qtest_add_func("/esp8266/phy/rf-init-word-property",
                   test_phy_rf_init_property);
    return g_test_run();
}

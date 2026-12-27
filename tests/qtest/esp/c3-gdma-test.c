/*
 * C3 GDMA EOF, bus-error and channel-reset contracts.
 * ESP32-C3 TRM v1.4, 2.4.5--2.4.7 and GDMA_OUT_EOF_DES_ADDR_CH0.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "qemu/osdep.h"
#include "qemu/bitops.h"
#include "hw/dma/esp32c3_gdma.h"
#include "esp-qtest.h"

#define C3_GDMA 0x6003f000
#define C3_IN   (C3_GDMA + DMA_CHAN_REGS_START)
#define C3_OUT  (C3_IN + DMA_DIR_REGS_SIZE)
#define C3_RAM  0x3fc90000
#define OWNER   BIT(31)
#define EOF_BIT BIT(30)

static void c3_desc(QTestState *qts, uint32_t addr, uint32_t cfg,
                     uint32_t buf, uint32_t next)
{
    qtest_writel(qts, addr, cfg);
    qtest_writel(qts, addr + 4, buf);
    qtest_writel(qts, addr + 8, next);
}

static void c3_start(QTestState *qts, uint32_t out, uint32_t in)
{
    qtest_writel(qts, C3_GDMA + A_DMA_INT_CLR, UINT32_MAX);
    qtest_writel(qts, C3_IN + A_DMA_CONF0, R_GDMA_IN_CONF0_MEM_TRANS_EN_MASK);
    qtest_writel(qts, C3_OUT + A_DMA_LINK,
                 (out & R_GDMA_OUT_LINK_ADDR_MASK) | R_GDMA_OUT_LINK_START_MASK);
    qtest_writel(qts, C3_IN + A_DMA_LINK,
                 (in & R_GDMA_IN_LINK_ADDR_MASK) | R_GDMA_IN_LINK_START_MASK);
}

static void test_c3_gdma_eof(void)
{
    QTestState *qts = qtest_init("-machine esp32c3");
    uint32_t out = C3_RAM, in = C3_RAM + 0x40;
    uint32_t src = C3_RAM + 0x100, dst = C3_RAM + 0x200;
    uint32_t value;

    qtest_writel(qts, src, 0x18c257af);
    qtest_writel(qts, src + 4, 0xe6b14039);
    c3_desc(qts, out, OWNER | (4 << 12) | 4, src, out + 0x10);
    c3_desc(qts, out + 0x10, OWNER | EOF_BIT | (4 << 12) | 4, src + 4, 0);
    c3_desc(qts, in, OWNER | 8, dst, 0);
    c3_start(qts, out, in);
    value = qtest_readl(qts, dst);
    g_assert_cmphex(value, ==, 0x18c257af);
    value = qtest_readl(qts, dst + 4);
    g_assert_cmphex(value, ==, 0xe6b14039);
    value = qtest_readl(qts, C3_OUT + A_DMA_SUC_EOF_DESC);
    g_assert_cmphex(value, ==, out + 0x10);
    value = qtest_readl(qts, C3_GDMA + A_DMA_INT_RAW);
    g_assert_cmphex(value & (R_DMA_INT_RAW_OUT_EOF_MASK |
                             R_DMA_INT_RAW_OUT_TOTAL_EOF_MASK), ==,
                    R_DMA_INT_RAW_OUT_EOF_MASK | R_DMA_INT_RAW_OUT_TOTAL_EOF_MASK);
    esp_qtest_quit(qts);
}

static void test_c3_gdma_bus_error(void)
{
    QTestState *qts = qtest_init("-machine esp32c3");
    uint32_t out = C3_RAM, in = C3_RAM + 0x40, dst = C3_RAM + 0x200;
    uint32_t value;

    qtest_writel(qts, dst, 0x18c257af);
    c3_desc(qts, out, OWNER | EOF_BIT | (4 << 12) | 4, 0x50000000, 0);
    c3_desc(qts, in, OWNER | 4, dst, 0);
    c3_start(qts, out, in);
    value = qtest_readl(qts, C3_GDMA + A_DMA_INT_RAW);
    g_assert_cmphex(value & R_DMA_INT_RAW_OUT_DSCR_ERR_MASK, ==,
                    R_DMA_INT_RAW_OUT_DSCR_ERR_MASK);
    value = qtest_readl(qts, dst);
    g_assert_cmphex(value, ==, 0x18c257af);
    value = qtest_readl(qts, in);
    g_assert_cmphex(value & OWNER, ==, OWNER);
    esp_qtest_quit(qts);
}

static void test_c3_gdma_reset_start(void)
{
    QTestState *qts = qtest_init("-machine esp32c3");
    uint32_t out = C3_RAM, in = C3_RAM + 0x40;
    uint32_t src = C3_RAM + 0x100, dst = C3_RAM + 0x200;
    uint32_t value;

    qtest_writel(qts, src, 0x18c257af);
    qtest_writel(qts, dst, 0xe6b14039);
    c3_desc(qts, out, OWNER | EOF_BIT | (4 << 12) | 4, src, 0);
    c3_desc(qts, in, OWNER | 4, dst, 0);
    qtest_writel(qts, C3_IN + A_DMA_CONF0, R_GDMA_IN_CONF0_MEM_TRANS_EN_MASK);
    qtest_writel(qts, C3_OUT + A_DMA_LINK,
                 (out & R_GDMA_OUT_LINK_ADDR_MASK) | R_GDMA_OUT_LINK_START_MASK);
    qtest_writel(qts, C3_OUT + A_DMA_CONF0, R_GDMA_OUT_CONF0_RST_MASK);
    qtest_writel(qts, C3_OUT + A_DMA_CONF0, 0);
    qtest_writel(qts, C3_IN + A_DMA_LINK,
                 (in & R_GDMA_IN_LINK_ADDR_MASK) | R_GDMA_IN_LINK_START_MASK);
    value = qtest_readl(qts, dst);
    g_assert_cmphex(value, ==, 0xe6b14039);
    value = qtest_readl(qts, C3_GDMA + A_DMA_INT_RAW);
    g_assert_cmphex(value & R_DMA_INT_RAW_OUT_TOTAL_EOF_MASK, ==, 0);
    esp_qtest_quit(qts);
}

static void register_c3_gdma_tests(void)
{
    if (qtest_has_machine("esp32c3")) {
        qtest_add_func("/esp/gdma/esp32c3/eof", test_c3_gdma_eof);
        qtest_add_func("/esp/gdma/esp32c3/bus-error", test_c3_gdma_bus_error);
        qtest_add_func("/esp/gdma/esp32c3/reset-start", test_c3_gdma_reset_start);
    }
}

ESP_QTEST_SUITE(register_c3_gdma_tests)

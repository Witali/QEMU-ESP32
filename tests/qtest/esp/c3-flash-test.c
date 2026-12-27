/*
 * C3 SPI1 flash phase compatibility, using synthetic data only.
 * Oracles: GD25Q32C Rev4.1 7.7--7.11; W25Q32JV RevI pp27--32;
 * ESP32-C3 TRM SPI_MEM USER/USER1/USER2/RD_STATUS phase controls.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "qemu/osdep.h"
#include "qemu/bitops.h"
#include "qemu/bswap.h"
#include "esp-qtest.h"

#define C3_SPI1 0x60002000
#define FLASH_SIZE (4 * 1024 * 1024)
#define TEST_ADDR 0x12340
#define USER_COMMAND BIT(31)
#define USER_ADDR BIT(30)
#define USER_DUMMY BIT(29)
#define USER_MISO BIT(28)
#define USER_MOSI BIT(27)

static void spi_write(QTestState *qts, unsigned offset, uint32_t value)
{
    qtest_writel(qts, C3_SPI1 + offset, value);
}

static uint32_t spi_read(QTestState *qts, uint8_t opcode, uint32_t ctrl,
                         bool mode, unsigned dummy_clocks)
{
    uint32_t user = USER_COMMAND | USER_ADDR | USER_MISO;

    if (dummy_clocks) {
        user |= USER_DUMMY;
    }
    spi_write(qts, 0x04, TEST_ADDR);
    spi_write(qts, 0x08, ctrl);
    spi_write(qts, 0x18, user);
    spi_write(qts, 0x1c, (23U << 26) |
              (dummy_clocks ? dummy_clocks - 1 : 0));
    spi_write(qts, 0x20, (7U << 28) | opcode);
    spi_write(qts, 0x28, 63); /* Eight data bytes */
    /* Eight mode bits, Fx exits continuous-read mode on both parts. */
    spi_write(qts, 0x2c, mode ? BIT(27) | (7U << 24) | (0xf0U << 16) : 0);
    spi_write(qts, 0x58, UINT32_MAX);
    spi_write(qts, 0x5c, UINT32_MAX);
    spi_write(qts, 0x00, BIT(18)); /* USR */
    return qtest_readl(qts, C3_SPI1 + 0x58);
}

static uint32_t spi_command(QTestState *qts, uint8_t opcode,
                            unsigned tx_bytes, unsigned rx_bytes,
                            uint32_t data)
{
    spi_write(qts, 0x08, 0);
    spi_write(qts, 0x18, USER_COMMAND | (tx_bytes ? USER_MOSI : 0) |
              (rx_bytes ? USER_MISO : 0));
    spi_write(qts, 0x20, (7U << 28) | opcode);
    spi_write(qts, 0x24, tx_bytes ? tx_bytes * 8 - 1 : 0);
    spi_write(qts, 0x28, rx_bytes ? rx_bytes * 8 - 1 : 0);
    spi_write(qts, 0x2c, 0);
    spi_write(qts, 0x58, data);
    spi_write(qts, 0x00, BIT(18));
    return qtest_readl(qts, C3_SPI1 + 0x58);
}

static void test_c3_flash_phases(const void *opaque)
{
    const char *family = opaque;
    static const uint8_t payload[] = {
        0x4c, 0x03, 0xd7, 0x95, 0x26, 0xb8, 0xe1, 0x5a, 0x69, 0xf2,
    };
    static const struct {
        uint8_t opcode;
        uint32_t ctrl;
        bool mode;
        unsigned dummy;
    } reads[] = {
        { 0x03, 0,       false, 0 }, /* Single read */
        { 0x0b, BIT(13), false, 8 }, /* Fast read, eight single clocks */
        { 0x3b, BIT(14), false, 8 }, /* Dual output, single dummy phase */
        { 0x6b, BIT(20), false, 8 }, /* Quad output, single dummy phase */
        { 0xbb, BIT(23), true,  0 }, /* Dual I/O, eight mode bits */
        { 0xeb, BIT(24), true,  4 }, /* Quad I/O, mode plus four quad clocks */
        /* Retained SSI convention for one input-delay compensation clock.
         * IDF spi_flash_hal.c:get_dummy_n derives such extra clocks from
         * input delay. This checks byte alignment, not analog sampling. */
        { 0x0b, BIT(13), false, 9 },
        { 0xbb, BIT(23), true,  1 },
        { 0xeb, BIT(24), true,  5 },
    };
    g_autofree uint8_t *image = g_malloc0(FLASH_SIZE);
    g_autofree char *path = NULL;
    g_autofree char *quoted_path = NULL;
    QTestState *qts;
    uint32_t value;
    bool ok;
    int fd, ret;

    fd = g_file_open_tmp("qtest-c3-flash-XXXXXX", &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    ret = close(fd);
    g_assert_cmpint(ret, ==, 0);
    memcpy(image + TEST_ADDR, payload, sizeof(payload));
    ok = g_file_set_contents(path, (const char *)image, FLASH_SIZE, NULL);
    g_assert_true(ok);
#ifdef _WIN32
    /* libqtest uses CreateProcess directly, which does not parse shell quotes. */
    quoted_path = g_strdup_printf("\"%s\"", path);
#else
    quoted_path = g_shell_quote(path);
#endif
    qts = qtest_initf("-machine esp32c3,flash-model=%s "
                      "-drive if=mtd,format=raw,snapshot=on,file=%s",
                      family, quoted_path);

    /* WREN, then write SR2.QE; verify through the part's RDSR2 command. */
    spi_command(qts, 0x06, 0, 0, 0);
    spi_command(qts, 0x31, 1, 0, 2);
    value = spi_command(qts, 0x35, 0, 1, 0);
    g_assert_cmphex(value & 2, ==, 2);

    for (unsigned i = 0; i < ARRAY_SIZE(reads); ++i) {
        g_test_message("%s opcode=0x%02x", family, reads[i].opcode);
        value = spi_read(qts, reads[i].opcode, reads[i].ctrl,
                          reads[i].mode, reads[i].dummy);
        g_assert_cmphex(value, ==, ldl_le_p(payload));
        value = qtest_readl(qts, C3_SPI1 + 0x5c);
        g_assert_cmphex(value, ==, ldl_le_p(payload + 4));
    }
    esp_qtest_quit(qts);
    ret = unlink(path);
    g_assert_cmpint(ret, ==, 0);
}

static void register_c3_flash_tests(void)
{
    if (qtest_has_machine("esp32c3")) {
        qtest_add_data_func("/esp/spi1/esp32c3/gd25q-phases", "gd25q",
                            test_c3_flash_phases);
        qtest_add_data_func("/esp/spi1/esp32c3/w25q-phases", "w25q",
                            test_c3_flash_phases);
    }
}

ESP_QTEST_SUITE(register_c3_flash_tests)

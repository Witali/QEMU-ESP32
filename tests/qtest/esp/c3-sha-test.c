/*
 * Functional SHA-224 context save/restore through C3 registers.
 * Official IDF v6.1.1 sha_hal.c uses eight words for a SHA-224 state.
 * Final digest oracle: the standard 56-byte SHA-224 known-answer message,
 * independently checked with Python hashlib (not the QEMU implementation).
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "qemu/osdep.h"
#include "qemu/bswap.h"
#include "esp-qtest.h"

#define C3_SHA 0x6003b000
#define SHA_START_REG 0x10
#define SHA_CONTINUE_REG 0x14
#define SHA_HASH_REG 0x40
#define SHA_MESSAGE_REG 0x80

static void sha_block(QTestState *qts, const uint8_t block[64], bool start)
{
    for (unsigned i = 0; i < 16; ++i) {
        qtest_writel(qts, C3_SHA + SHA_MESSAGE_REG + 4 * i,
                     ldl_le_p(block + 4 * i));
    }
    qtest_writel(qts, C3_SHA + (start ? SHA_START_REG : SHA_CONTINUE_REG), 1);
}

static void test_c3_sha224_context(void)
{
    static const char message[] =
        "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    static const uint32_t expected[] = {
        0x168b3875, 0xcc762751, 0xa15dba5d, 0x500189fd,
        0x5c45c6b0, 0x198bf5b4, 0x25255252,
    };
    uint8_t padded[128] = { 0 };
    uint8_t other[64] = { 0 };
    uint32_t saved[8];
    QTestState *qts = qtest_init("-machine esp32c3");

    memcpy(padded, message, sizeof(message) - 1);
    padded[56] = 0x80;
    padded[126] = 1;
    padded[127] = 0xc0; /* Message length = 448 bits, big endian. */
    other[0] = 0x63;
    other[1] = 0x80;
    other[63] = 8;
    qtest_writel(qts, C3_SHA, 1); /* SHA-224 mode */

    sha_block(qts, padded, true);
    for (unsigned i = 0; i < ARRAY_SIZE(saved); ++i) {
        saved[i] = qtest_readl(qts, C3_SHA + SHA_HASH_REG + 4 * i);
    }
    /* A second stream replaces the engine's private calculation context. */
    sha_block(qts, other, true);
    for (unsigned i = 0; i < ARRAY_SIZE(saved); ++i) {
        qtest_writel(qts, C3_SHA + SHA_HASH_REG + 4 * i, saved[i]);
    }
    sha_block(qts, padded + 64, false);
    for (unsigned i = 0; i < ARRAY_SIZE(expected); ++i) {
        uint32_t value = qtest_readl(qts, C3_SHA + SHA_HASH_REG + 4 * i);
        g_assert_cmphex(value, ==, expected[i]);
    }
    esp_qtest_quit(qts);
}

static void register_c3_sha_tests(void)
{
    if (qtest_has_machine("esp32c3")) {
        qtest_add_func("/esp/sha/esp32c3/sha224-context", test_c3_sha224_context);
    }
}

ESP_QTEST_SUITE(register_c3_sha_tests)

/*
 * Classic ESP32 RNG interface regression, not a physical entropy-quality test.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "qemu/osdep.h"
#include "libqtest.h"

/* Independent literal: classic ESP32 WDEV + RNG offset, not a device header. */
#define ESP32_RANDOM_WORD 0x3ff75144
#define RANDOM_WORD_COUNT 32

static QTestState *start_rng(void)
{
    /* Explicit seed is confined to this fixture; normal guests keep entropy. */
    return qtest_init("-machine esp32 -nic none -serial null -serial null "
                      "-seed 0x32");
}

static void test_rng_readonly(void)
{
    uint32_t reference[RANDOM_WORD_COUNT];
    uint32_t observed[RANDOM_WORD_COUNT];
    uint32_t different = 0;
    QTestState *s = start_rng();

    for (unsigned i = 0; i < RANDOM_WORD_COUNT; i++) {
        reference[i] = qtest_readl(s, ESP32_RANDOM_WORD);
        different |= reference[i] ^ reference[0];
    }
    qtest_quit(s);
    g_assert_cmphex(different, !=, 0);

    s = start_rng();
    g_test_message("Checking RNG write nonmutation and process survival");
    for (unsigned i = 0; i < RANDOM_WORD_COUNT; i++) {
        qtest_writel(s, ESP32_RANDOM_WORD, ~reference[i]);
        observed[i] = qtest_readl(s, ESP32_RANDOM_WORD);
    }
    qtest_quit(s);
    /* QTest OK does not expose MemTxResult or prove guest CPU fault delivery. */
    g_assert_cmpmem(reference, sizeof(reference), observed, sizeof(observed));
}

int main(int argc, char **argv)
{
    g_test_init(&argc, &argv, NULL);
    qtest_add_func("/esp32/rng/readonly-stream", test_rng_readonly);
    return g_test_run();
}

/* Fixed work, not a clock-limited loop. No SD, LCD, DAC or network driver. */
#include <assert.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include "esp_attr.h"
#include "esp_private/esp_clk.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static inline uint32_t cycles(void)
{
    uint32_t value;
    __asm__ volatile("rsr.ccount %0" : "=a"(value));
    return value;
}

/* Exactly 8 instructions per positive iteration: three LCG steps followed
 * by the decrement and branch. Register-only body; compiler cannot fold it.
 * The return/prologue, IRQs and task scheduling are outside that count.
 */
uint32_t IRAM_ATTR __attribute__((noinline)) fixed_work_kernel(uint32_t n,
                                                             uint32_t value)
{
    if (!n) {
        return value;
    }
    const uint32_t multiplier = 1664525, increment = 1013904223;
    __asm__ volatile(
        "1:\n"
        "mull %0, %0, %2\n"
        "add %0, %0, %3\n"
        "mull %0, %0, %2\n"
        "add %0, %0, %3\n"
        "mull %0, %0, %2\n"
        "add %0, %0, %3\n"
        "addi %1, %1, -1\n"
        "bnez %1, 1b\n"
        : "+&a"(value), "+&a"(n)
        : "a"(multiplier), "a"(increment)
        : "memory");
    return value;
}

/* Independent O(log N) oracle for the 3*N modulo-2^32 LCG updates. */
static uint32_t expected(uint32_t n, uint32_t value)
{
    uint32_t mul = 1664525, inc = 1013904223, am = 1, ai = 0;
    for (uint32_t steps = n * 3; steps; steps >>= 1) {
        if (steps & 1) {
            am *= mul;
            ai = ai * mul + inc;
        }
        inc *= mul + 1;
        mul *= mul;
    }
    return am * value + ai;
}

void app_main(void)
{
    const uint32_t seed = 0x12345678;
    assert(fixed_work_kernel(1000000, seed) == expected(1000000, seed));
    printf("BENCH_CONFIG cpu_hz=%d apb_hz=%d cpu=%d kernel=%p instructions_per_iteration=8\n",
           esp_clk_cpu_freq(), esp_clk_apb_freq(), xPortGetCoreID(), fixed_work_kernel);
    /* No-work handshakes bracket three repetitions of each fixed workload. */
    const uint32_t counts[] = {0, 0, 0,
        128000000, 512000000, 1024000000,
        128000000, 512000000, 1024000000,
        128000000, 512000000, 1024000000, 0, 0, 0};
    for (unsigned index = 0; index < sizeof(counts) / sizeof(counts[0]); ++index) {
        uint32_t n = counts[index];
        printf("BENCH_READY index=%u iterations=%" PRIu32 "\n", index, n);
        fflush(stdout);
        int ch;
        do {
            ch = getchar();
            if (ch == EOF) {
                clearerr(stdin);
                vTaskDelay(1);
            }
        } while (ch != 'G');
        int64_t us0 = esp_timer_get_time();
        uint32_t cc0 = cycles();
        uint32_t result = fixed_work_kernel(n, seed);
        uint32_t cc1 = cycles();
        int64_t us1 = esp_timer_get_time();
        assert(result == expected(n, seed));
        printf("BENCH_RESULT index=%u iterations=%" PRIu32 " us0=%" PRIi64
               " us1=%" PRIi64 " cc0=%" PRIu32 " cc1=%" PRIu32 " checksum=%" PRIu32 "\n",
               index, n, us0, us1, cc0, cc1, result);
        fflush(stdout);
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    printf("BENCH_DONE samples=15\n");
    fflush(stdout);
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

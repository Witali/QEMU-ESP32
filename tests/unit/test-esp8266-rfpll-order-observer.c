/* SPDX-License-Identifier: CC0-1.0
 * Synthetic controls of the actual portable reducer; no physical values.
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../fixtures/esp8266-sdk-station-checkpoints/rfpll_order_trace.h"

#define CHECK(condition) do { if (!(condition)) { return __LINE__; } } while (0)

static void read_status(struct rfpll_order_trace *s, uint32_t phase,
                        uint8_t value, uint32_t cycle)
{
    rfpll_order_observe(s, 0, 0x62, 1, 7, value, phase, cycle);
}

static void write_reset(struct rfpll_order_trace *s, uint32_t cycle)
{
    rfpll_order_observe(s, 1, 0x63, 0, 1, 0xf3, 1, cycle);
}

static int empty_layout(void)
{
    struct rfpll_order_trace s = { 0 };
    CHECK(sizeof(s) == 3116 && sizeof(s.events[0]) == 24);
    CHECK(s.operations == 0 && s.stored == 0 && s.saturated == 0);
    return 0;
}

static int ignore_other_targets(void)
{
    struct rfpll_order_trace s = { 0 };
    rfpll_order_observe(&s, 0, 0x62, 1, 5, 3, 1, 0);
    rfpll_order_observe(&s, 0, 0x63, 0, 7, 3, 1, 0);
    rfpll_order_observe(&s, 1, 0x62, 0, 7, 3, 1, 0);
    rfpll_order_observe(&s, 1, 0x63, 1, 1, 3, 1, 0);
    rfpll_order_observe(&s, 1, 0x77, 0, 1, 3, 1, 0);
    rfpll_order_observe(&s, 2, 0x62, 1, 7, 3, 1, 0);
    CHECK(s.operations == 0 && s.stored == 0 && s.invalid_phase == 0);
    return 0;
}

static int reset_tuple_and_wrapping_counter(void)
{
    struct rfpll_order_trace s = { 0 };
    write_reset(&s, UINT32_MAX);
    read_status(&s, 1, 0, 0);
    read_status(&s, 1, 0x80, 1);
    CHECK(s.operations == 3 && s.writes == 1 && s.reads == 2 && s.stored == 3);
    CHECK(s.events[0].key == 0x630001 && s.events[0].value == 0xf3);
    CHECK(s.events[0].cycle == UINT32_MAX && s.events[1].cycle == 0);
    CHECK(s.events[2].operation == 3 && s.events[2].value == 0x80);
    return 0;
}

static int compress_only_unchanged_reads(void)
{
    struct rfpll_order_trace s = { 0 };
    read_status(&s, 1, 5, 0);
    read_status(&s, 1, 5, 1);
    read_status(&s, 1, 6, 2);
    read_status(&s, 1, 6, 3);
    CHECK(s.operations == 4 && s.reads == 4 && s.repeated_reads == 2);
    CHECK(s.stored == 2 && s.events[1].operation == 3);
    return 0;
}

static int writes_force_first_read_record(void)
{
    struct rfpll_order_trace s = { 0 };
    read_status(&s, 1, 5, 0);
    read_status(&s, 1, 5, 1);
    write_reset(&s, 2);
    write_reset(&s, 3);
    read_status(&s, 1, 5, 4);
    read_status(&s, 1, 5, 5);
    CHECK(s.operations == 6 && s.reads == 4 && s.writes == 2);
    CHECK(s.stored == 4 && s.repeated_reads == 2);
    CHECK(s.events[1].operation == 3 && s.events[2].operation == 4);
    CHECK(s.events[3].operation == 5 && s.events[3].value == 5);
    return 0;
}

static int phase_changes_are_retained(void)
{
    struct rfpll_order_trace s = { 0 };
    read_status(&s, 1, 5, 0);
    read_status(&s, 2, 5, 1);
    read_status(&s, 1, 5, 2);
    CHECK(s.stored == 3 && s.repeated_reads == 0);
    CHECK(s.events[2].phase == 1);
    return 0;
}

static int bounded_events_keep_counts(void)
{
    struct guarded { uint32_t before; struct rfpll_order_trace s; uint32_t after; } g;
    memset(&g, 0, sizeof(g));
    g.before = 0x13579bdf;
    g.after = 0x2468ace0;
    for (uint32_t i = 0; i < 132; i++) {
        read_status(&g.s, 1, i & 1, i);
    }
    read_status(&g.s, 1, 1, 132);
    write_reset(&g.s, 133);
    read_status(&g.s, 1, 1, 134);
    CHECK(g.s.operations == 135 && g.s.reads == 134 && g.s.writes == 1);
    CHECK(g.s.stored == 128 && g.s.dropped == 6 && g.s.repeated_reads == 1);
    CHECK(g.s.events[127].operation == 128 && g.s.saturated == 0);
    CHECK(g.before == 0x13579bdf && g.after == 0x2468ace0);
    return 0;
}

static int invalid_phase_is_explicit(void)
{
    struct rfpll_order_trace s = { 0 };
    read_status(&s, 8, 5, 0);
    read_status(&s, UINT32_MAX, 5, 1);
    CHECK(s.operations == 2 && s.invalid_phase == 2 && s.stored == 0);
    CHECK(s.reads == 0 && s.writes == 0);
    return 0;
}

static int saturation_does_not_wrap(void)
{
    struct rfpll_order_trace s = { 0 };
    s.operations = s.reads = s.repeated_reads = UINT32_MAX;
    s.have_read = 1;
    s.previous_value = 5;
    s.previous_phase = 1;
    read_status(&s, 1, 5, 0);
    CHECK(s.saturated == 1 && s.operations == UINT32_MAX);
    CHECK(s.reads == UINT32_MAX && s.repeated_reads == UINT32_MAX);
    s.writes = s.dropped = UINT32_MAX;
    s.stored = 128;
    write_reset(&s, 1);
    CHECK(s.writes == UINT32_MAX && s.dropped == UINT32_MAX && s.stored == 128);
    return 0;
}

static int arbitrary_rf_write_bytes_are_observed(void)
{
    struct rfpll_order_trace s = { 0 };
    for (uint32_t value = 0; value < 256; value++) {
        rfpll_order_observe(&s, 1, 0x62, 1, value, value, 1, value);
    }
    CHECK(s.operations == 256 && s.writes == 256 && s.reads == 0);
    CHECK(s.stored == 128 && s.dropped == 128 && s.saturated == 0);
    CHECK(s.events[127].key == 0x62017f && s.events[127].value == 127);
    return 0;
}

int main(void)
{
    int (*tests[])(void) = { empty_layout, ignore_other_targets,
        reset_tuple_and_wrapping_counter, compress_only_unchanged_reads,
        writes_force_first_read_record, phase_changes_are_retained,
        bounded_events_keep_counts, invalid_phase_is_explicit,
        saturation_does_not_wrap, arbitrary_rf_write_bytes_are_observed };
    for (unsigned i = 0; i < sizeof(tests) / sizeof(tests[0]); i++) {
        int result = tests[i]();
        if (result != 0) {
            fprintf(stderr, "RFPLL order synthetic case %u failed at line %d\n", i, result);
            return 1;
        }
    }
    puts("PASS: 10 passive RFPLL order synthetic cases");
    return 0;
}

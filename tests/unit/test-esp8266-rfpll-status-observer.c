/* SPDX-License-Identifier: CC0-1.0
 * Portable synthetic controls for the passive observer's actual C reducer.
 * No Xtensa instruction, firmware, device or captured physical data is used.
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../fixtures/esp8266-sdk-station-checkpoints/rfpll_status_trace.h"

#define CHECK(condition) do { if (!(condition)) { return __LINE__; } } while (0)

static int empty(void)
{
    struct rfpll_status_trace s = { 0 };
    CHECK(sizeof(s) == 1312);
    CHECK(s.reads == 0 && s.changes == 0 && s.saturated == 0);
    return 0;
}

static int values_and_wrapping_cycles(void)
{
    struct rfpll_status_trace s = { 0 };
    rfpll_status_observe(&s, 1, 0, UINT32_MAX);
    rfpll_status_observe(&s, 1, 0x80, 0);
    rfpll_status_observe(&s, 1, 0x81, 1);
    rfpll_status_observe(&s, 1, 0x81, 2);
    CHECK(s.reads == 4 && s.changes == 3 && s.dropped_changes == 0);
    CHECK(s.phases[1].predicate_false == 1 && s.phases[1].predicate_true == 3);
    CHECK(s.phases[1].first == 0 && s.phases[1].last == 0x81);
    CHECK(s.phases[1].first_cycle == UINT32_MAX && s.phases[1].last_cycle == 2);
    CHECK(s.phases[1].value_changes == 2 && s.events[2].read == 3);
    return 0;
}

static int phase_interleaving(void)
{
    struct rfpll_status_trace s = { 0 };
    rfpll_status_observe(&s, 1, 0x80, 10);
    rfpll_status_observe(&s, 2, 0x80, 11);
    rfpll_status_observe(&s, 1, 0x80, 12);
    CHECK(s.reads == 3 && s.changes == 3);
    CHECK(s.phases[1].reads == 2 && s.phases[2].reads == 1);
    CHECK(s.phases[1].value_changes == 0 && s.phases[2].value_changes == 0);
    CHECK(s.events[2].phase == 1 && s.phases[1].last_cycle == 12);
    return 0;
}

static int bounded_changes_keep_full_counters(void)
{
    struct guarded { uint32_t before; struct rfpll_status_trace state; uint32_t after; } g;
    memset(&g, 0, sizeof(g));
    g.before = 0x13579bdf;
    g.after = 0x2468ace0;
    for (uint32_t i = 0; i < 70; i++) {
        rfpll_status_observe(&g.state, 3, (i & 1) ? 0x80 : 0, i);
    }
    CHECK(g.state.changes == 64 && g.state.dropped_changes == 6);
    CHECK(g.state.reads == 70 && g.state.phases[3].value_changes == 69);
    CHECK(g.state.phases[3].predicate_false == 35 && g.state.phases[3].predicate_true == 35);
    CHECK(g.state.events[63].read == 64 && g.state.phases[3].last == 0x80);
    CHECK(g.before == 0x13579bdf && g.after == 0x2468ace0);
    return 0;
}

static int invalid_phase_is_explicit(void)
{
    struct rfpll_status_trace s = { 0 };
    rfpll_status_observe(&s, 8, 0x80, 1);
    rfpll_status_observe(&s, UINT32_MAX, 0x80, 2);
    CHECK(s.reads == 2 && s.invalid_phase == 2 && s.changes == 0);
    for (uint32_t i = 0; i < RFPLL_STATUS_PHASES; i++) {
        CHECK(s.phases[i].reads == 0);
    }
    return 0;
}

static int saturation_does_not_wrap(void)
{
    struct rfpll_status_trace s = { 0 };
    s.reads = UINT32_MAX;
    s.phases[0].reads = UINT32_MAX;
    s.phases[0].predicate_true = UINT32_MAX;
    s.phases[0].last = 0;
    s.phases[0].value_changes = UINT32_MAX;
    s.have_previous = 1;
    s.changes = RFPLL_STATUS_CHANGES;
    s.dropped_changes = UINT32_MAX;
    rfpll_status_observe(&s, 0, 0x80, 3);
    CHECK(s.saturated == 1 && s.reads == UINT32_MAX);
    CHECK(s.phases[0].reads == UINT32_MAX && s.phases[0].predicate_true == UINT32_MAX);
    CHECK(s.phases[0].value_changes == UINT32_MAX && s.dropped_changes == UINT32_MAX);
    CHECK(s.changes == RFPLL_STATUS_CHANGES && s.phases[0].last == 0x80);
    return 0;
}

static int all_byte_values(void)
{
    struct rfpll_status_trace s = { 0 };
    for (uint32_t i = 0; i < 256; i++) {
        rfpll_status_observe(&s, 0, i, i);
    }
    CHECK(s.reads == 256 && s.changes == 64 && s.dropped_changes == 192);
    CHECK(s.phases[0].predicate_false == 128 && s.phases[0].predicate_true == 128);
    CHECK(s.phases[0].first == 0 && s.phases[0].last == 255);
    CHECK(s.phases[0].value_changes == 255 && s.saturated == 0);
    return 0;
}

int main(void)
{
    int (*tests[])(void) = { empty, values_and_wrapping_cycles, phase_interleaving,
        bounded_changes_keep_full_counters, invalid_phase_is_explicit,
        saturation_does_not_wrap, all_byte_values };
    for (unsigned i = 0; i < sizeof(tests) / sizeof(tests[0]); i++) {
        int result = tests[i]();
        if (result != 0) {
            fprintf(stderr, "RFPLL observer synthetic case %u failed at line %d\n", i, result);
            return 1;
        }
    }
    puts("PASS: 7 passive RFPLL observer synthetic cases");
    return 0;
}

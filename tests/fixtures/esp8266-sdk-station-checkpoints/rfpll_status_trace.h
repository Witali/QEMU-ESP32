/* SPDX-License-Identifier: CC0-1.0
 * Passive statistics of successful SDK read callbacks for block0x62/host1/reg7.
 * Call observe only under the observer's short interrupt lock, after the real
 * SDK read returns. No I2C operation, allocation, clock conversion or I/O here.
 * Bit7 is the pinned SDK polling predicate, not a physical-ready specification.
 */
#ifndef ESP8266_RFPLL_STATUS_TRACE_H
#define ESP8266_RFPLL_STATUS_TRACE_H

#include <stdint.h>

#define RFPLL_STATUS_PHASES 8U
#define RFPLL_STATUS_CHANGES 64U
#define RFPLL_STATUS_SDK_POLL_MASK (1U << 7)

struct rfpll_status_phase {
    uint32_t reads, predicate_false, predicate_true;
    uint32_t first, last, first_cycle, last_cycle, value_changes;
};

struct rfpll_status_change {
    uint32_t read, phase, value, cycle;
};

struct rfpll_status_trace {
    uint32_t reads, changes, dropped_changes, invalid_phase, saturated;
    uint32_t have_previous, previous_value, previous_phase;
    struct rfpll_status_phase phases[RFPLL_STATUS_PHASES];
    struct rfpll_status_change events[RFPLL_STATUS_CHANGES];
};

static inline __attribute__((always_inline)) void rfpll_status_increment(
    volatile uint32_t *count, volatile struct rfpll_status_trace *trace)
{
    if (*count == UINT32_MAX) {
        trace->saturated = 1;
    } else {
        (*count)++;
    }
}

static inline __attribute__((always_inline)) void rfpll_status_observe(
    volatile struct rfpll_status_trace *trace, uint32_t phase,
    uint8_t value, uint32_t cycle)
{
    volatile struct rfpll_status_phase *current;

    rfpll_status_increment(&trace->reads, trace);
    if (phase >= RFPLL_STATUS_PHASES) {
        rfpll_status_increment(&trace->invalid_phase, trace);
        return;
    }
    current = &trace->phases[phase];
    if (current->reads == 0) {
        current->first = value;
        current->first_cycle = cycle;
    } else if (current->last != value) {
        rfpll_status_increment(&current->value_changes, trace);
    }
    current->last = value;
    current->last_cycle = cycle;
    rfpll_status_increment(&current->reads, trace);
    if (value & RFPLL_STATUS_SDK_POLL_MASK) {
        rfpll_status_increment(&current->predicate_true, trace);
    } else {
        rfpll_status_increment(&current->predicate_false, trace);
    }
    if (!trace->have_previous || trace->previous_value != value ||
        trace->previous_phase != phase) {
        if (trace->changes < RFPLL_STATUS_CHANGES) {
            volatile struct rfpll_status_change *event =
                &trace->events[trace->changes++];
            event->read = trace->reads;
            event->phase = phase;
            event->value = value;
            event->cycle = cycle;
        } else {
            rfpll_status_increment(&trace->dropped_changes, trace);
        }
    }
    trace->have_previous = 1;
    trace->previous_value = value;
    trace->previous_phase = phase;
}

#endif

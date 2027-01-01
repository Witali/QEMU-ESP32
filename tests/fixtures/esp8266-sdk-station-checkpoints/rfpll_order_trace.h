/* SPDX-License-Identifier: CC0-1.0
 * Bounded post-return journal for selected existing SDK internal-I2C calls.
 * Call only under the observer's interrupt lock after the real callee returns.
 * This records software completion order, not atomic bus order or causality.
 * No extra I2C operation, allocation, output or clock conversion is performed.
 */
#ifndef ESP8266_RFPLL_ORDER_TRACE_H
#define ESP8266_RFPLL_ORDER_TRACE_H

#include <stdint.h>

#define RFPLL_ORDER_PHASES 8U
#define RFPLL_ORDER_EVENTS 128U
#define RFPLL_ORDER_READ 0U
#define RFPLL_ORDER_WRITE 1U
#define RFPLL_ORDER_HOST1_BLOCK 0x62U
#define RFPLL_ORDER_SDM_BLOCK 0x63U
#define RFPLL_ORDER_STATUS_REGISTER 7U

struct rfpll_order_event {
    uint32_t operation, kind, key, value, phase, cycle;
};

struct rfpll_order_trace {
    uint32_t operations, reads, writes, repeated_reads, stored, dropped;
    uint32_t invalid_phase, saturated;
    uint32_t have_read, previous_value, previous_phase;
    struct rfpll_order_event events[RFPLL_ORDER_EVENTS];
};

static inline __attribute__((always_inline)) void rfpll_order_increment(
    volatile uint32_t *count, volatile struct rfpll_order_trace *trace)
{
    if (*count == UINT32_MAX) {
        trace->saturated = 1;
    } else {
        (*count)++;
    }
}

static inline __attribute__((always_inline)) void rfpll_order_observe(
    volatile struct rfpll_order_trace *trace, uint32_t kind,
    uint8_t block, uint8_t host, uint8_t reg, uint8_t value,
    uint32_t phase, uint32_t cycle)
{
    int status_read = kind == RFPLL_ORDER_READ &&
        block == RFPLL_ORDER_HOST1_BLOCK && host == 1 &&
        reg == RFPLL_ORDER_STATUS_REGISTER;
    int selected_write = kind == RFPLL_ORDER_WRITE &&
        ((block == RFPLL_ORDER_HOST1_BLOCK && host == 1) ||
         (block == RFPLL_ORDER_SDM_BLOCK && host == 0));

    if (!status_read && !selected_write) {
        return;
    }
    rfpll_order_increment(&trace->operations, trace);
    if (phase >= RFPLL_ORDER_PHASES) {
        rfpll_order_increment(&trace->invalid_phase, trace);
        return;
    }
    if (status_read) {
        rfpll_order_increment(&trace->reads, trace);
        if (trace->have_read && trace->previous_value == value &&
            trace->previous_phase == phase) {
            rfpll_order_increment(&trace->repeated_reads, trace);
            return;
        }
        trace->have_read = 1;
        trace->previous_value = value;
        trace->previous_phase = phase;
    } else {
        rfpll_order_increment(&trace->writes, trace);
        /* Keep the first read after EVERY selected write, even unchanged. */
        trace->have_read = 0;
    }
    if (trace->stored < RFPLL_ORDER_EVENTS) {
        volatile struct rfpll_order_event *event =
            &trace->events[trace->stored++];
        event->operation = trace->operations;
        event->kind = kind;
        event->key = ((uint32_t)block << 16) | ((uint32_t)host << 8) | reg;
        event->value = value;
        event->phase = phase;
        event->cycle = cycle;
    } else {
        rfpll_order_increment(&trace->dropped, trace);
    }
}

#endif

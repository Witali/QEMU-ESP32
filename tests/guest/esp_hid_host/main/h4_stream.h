/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef TEST_H4_STREAM_H
#define TEST_H4_STREAM_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* One owner, externally serialized. No allocation, resynchronization or retries.
 * Pinned Bluedroid bt_target.h declares L2CAP_MTU_SIZE1691 in Host Buffer
 * Size. Back that complete ACL payload plus all five H4/HCI header bytes. */
#define TEST_H4_CAPACITY 1696
#define TEST_H4_TX_SLOTS 4
typedef struct TestH4Packet {
    uint8_t bytes[TEST_H4_CAPACITY];
    size_t length, offset;
} TestH4Packet;
typedef struct TestH4Stream {
    TestH4Packet tx[TEST_H4_TX_SLOTS], rx;
    unsigned head, count;
    uint32_t sent, received, errors;
    bool failed;
} TestH4Stream;

void test_h4_init(TestH4Stream *s);
bool test_h4_enqueue(TestH4Stream *s, const uint8_t *p, size_t n);
const uint8_t *test_h4_pending(const TestH4Stream *s, size_t *n);
bool test_h4_advance(TestH4Stream *s, size_t n);
/* Feed exactly one byte; return 1 for a complete retained RX packet, 0 while
 * incomplete, -1 terminal. The caller must deliver/copy, then release it. */
int test_h4_receive(TestH4Stream *s, uint8_t byte);
bool test_h4_release(TestH4Stream *s);
void test_h4_fail(TestH4Stream *s);
/* Event-queue saturation can hide a dropped hardware-error event. */
bool test_h4_uart_events(TestH4Stream *s, unsigned waiting, unsigned drained,
                         unsigned capacity, bool hardware_error);
#endif

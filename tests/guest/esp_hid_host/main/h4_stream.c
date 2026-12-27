/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "h4_stream.h"
#include <string.h>

void test_h4_init(TestH4Stream *s)
{
    memset(s, 0, sizeof(*s));
}

void test_h4_fail(TestH4Stream *s)
{
    if (!s->failed) {
        s->failed = true;
        s->errors++;
    }
}

bool test_h4_uart_events(TestH4Stream *s, unsigned waiting, unsigned drained,
                         unsigned capacity, bool hardware_error)
{
    if (!capacity || waiting >= capacity || drained >= capacity || hardware_error) {
        test_h4_fail(s);
    }
    return !s->failed;
}

static size_t packet_size(const uint8_t *p, size_t n, bool receive)
{
    if (!n || (receive ? p[0] != 2 && p[0] != 4 : p[0] != 1 && p[0] != 2)) {
        return 0;
    }
    if (p[0] == 2) {
        return n < 5 ? 5 : 5u + p[3] + ((size_t)p[4] << 8);
    }
    if (p[0] == 1) {
        return n < 4 ? 4 : 4u + p[3];
    }
    return n < 3 ? 3 : 3u + p[2];
}

bool test_h4_enqueue(TestH4Stream *s, const uint8_t *p, size_t n)
{
    TestH4Packet *q;
    if (s->failed) {
        return false;
    }
    if (!p || !n || n > TEST_H4_CAPACITY ||
        (p[0] == 1 ? n < 4 : n < 5) || packet_size(p, n, false) != n ||
        s->count == TEST_H4_TX_SLOTS) {
        test_h4_fail(s);
        return false;
    }
    q = &s->tx[(s->head + s->count++) % TEST_H4_TX_SLOTS];
    memcpy(q->bytes, p, n); /* Sender may immediately free or reuse its packet. */
    q->length = n;
    q->offset = 0;
    return true;
}

const uint8_t *test_h4_pending(const TestH4Stream *s, size_t *n)
{
    const TestH4Packet *q = &s->tx[s->head];
    *n = s->count && !s->failed ? q->length - q->offset : 0;
    return *n ? q->bytes + q->offset : NULL;
}

bool test_h4_advance(TestH4Stream *s, size_t n)
{
    TestH4Packet *q = &s->tx[s->head];
    size_t pending;
    test_h4_pending(s, &pending);
    if (!pending || n > pending) {
        test_h4_fail(s);
        return false;
    }
    q->offset += n; /* Zero/short writes retain every unsent byte. */
    if (q->offset == q->length) {
        memset(q, 0, sizeof(*q));
        s->head = (s->head + 1) % TEST_H4_TX_SLOTS;
        s->count--;
        s->sent++;
    }
    return true;
}

int test_h4_receive(TestH4Stream *s, uint8_t byte)
{
    TestH4Packet *q = &s->rx;
    size_t needed;
    if (s->failed) {
        return -1;
    }
    if (q->offset || q->length == TEST_H4_CAPACITY) {
        test_h4_fail(s);
        return -1;
    }
    q->bytes[q->length++] = byte;
    needed = packet_size(q->bytes, q->length, true);
    if (!needed || needed > TEST_H4_CAPACITY || q->length > needed) {
        test_h4_fail(s);
        return -1;
    }
    /* Header lengths alone are not packet completion. */
    if ((q->bytes[0] == 2 && q->length < 5) ||
        (q->bytes[0] == 4 && q->length < 3) || q->length != needed) {
        return 0;
    }
    q->offset = 1; /* Retained packet; no next byte before release. */
    s->received++;
    return 1;
}

bool test_h4_release(TestH4Stream *s)
{
    if (s->failed || !s->rx.offset) {
        test_h4_fail(s);
        return false;
    }
    memset(&s->rx, 0, sizeof(s->rx));
    return true;
}

/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "main/h4_stream.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned checks;
#define CHECK(c) do { checks++; if (!(c)) { \
    fprintf(stderr, "H4 failed line %d: %s\n", __LINE__, #c); exit(1); \
} } while (0)

static void receive(TestH4Stream *s, const uint8_t *p, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        CHECK(test_h4_receive(s, p[i]) == (i + 1 == n));
    }
    CHECK(s->rx.length == n && !memcmp(s->rx.bytes, p, n));
    CHECK(test_h4_release(s));
}

int main(void)
{
    TestH4Stream s;
    uint8_t command[] = { 1, 3, 12, 0 };
    const uint8_t event[] = { 4, 14, 4, 1, 3, 12, 0 };
    const uint8_t empty_event[] = { 4, 0xff, 0 };
    const uint8_t empty_acl[] = { 2, 1, 0x20, 0, 0 };
    uint8_t maximum[TEST_H4_CAPACITY] = {
        2, 1, 0, (TEST_H4_CAPACITY - 5) & 0xff, (TEST_H4_CAPACITY - 5) >> 8
    };
    size_t n;
    test_h4_init(&s);
    CHECK(!test_h4_pending(&s, &n) && !n);
    for (unsigned i = 0; i < 4; i++) {
        CHECK(test_h4_enqueue(&s, command, sizeof(command)));
    }
    command[1] = 0; /* Queued TX must own a copy, not the host's allocation. */
    for (unsigned i = 0; i < 4; i++) {
        const uint8_t *p = test_h4_pending(&s, &n);
        CHECK(n == 4 && p[1] == 3);
        CHECK(test_h4_advance(&s, 0));
        CHECK(test_h4_pending(&s, &n) == p && n == 4);
        CHECK(test_h4_advance(&s, 1));
        p = test_h4_pending(&s, &n);
        CHECK(n == 3 && p[0] == 3);
        CHECK(test_h4_advance(&s, 2));
        CHECK(*test_h4_pending(&s, &n) == 0 && n == 1);
        CHECK(test_h4_advance(&s, 1));
    }
    CHECK(s.sent == 4 && !s.count);
    for (unsigned i = 0; i < 16; i++) {
        CHECK(test_h4_enqueue(&s, maximum, sizeof(maximum)));
        CHECK(test_h4_advance(&s, sizeof(maximum)));
    }
    maximum[2] = 0x20;
    for (unsigned i = 0; i < 16; i++) {
        receive(&s, event, sizeof(event));
        receive(&s, empty_event, sizeof(empty_event));
        receive(&s, empty_acl, sizeof(empty_acl));
        receive(&s, maximum, sizeof(maximum));
    }
    CHECK(s.received == 64 && !s.errors);
    CHECK(test_h4_enqueue(&s, command, sizeof(command)));
    CHECK(!test_h4_advance(&s, 5) && s.failed && s.errors == 1);
    CHECK(!test_h4_pending(&s, &n) && !n);
    CHECK(test_h4_receive(&s, 4) == -1);
    test_h4_fail(&s);
    CHECK(s.errors == 1);
    test_h4_init(&s);
    for (unsigned i = 0; i < 4; i++) {
        CHECK(test_h4_enqueue(&s, command, sizeof(command)));
    }
    CHECK(!test_h4_enqueue(&s, command, sizeof(command)) && s.failed);
    for (unsigned type = 0; type < 256; type++) {
        if (type == 2 || type == 4) { continue; }
        test_h4_init(&s);
        CHECK(test_h4_receive(&s, type) == -1 && s.errors == 1);
    }
    for (unsigned length = TEST_H4_CAPACITY - 4; length <= 65535; length += 113) {
        const uint8_t header[] = { 2, 1, 0x20, length, length >> 8 };
        test_h4_init(&s);
        for (unsigned i = 0; i < 4; i++) {
            CHECK(test_h4_receive(&s, header[i]) == 0);
        }
        CHECK(test_h4_receive(&s, header[4]) == -1 && s.failed);
    }
    test_h4_init(&s);
    for (unsigned i = 0; i < sizeof(event); i++) {
        CHECK(test_h4_receive(&s, event[i]) == (i + 1 == sizeof(event)));
    }
    CHECK(test_h4_receive(&s, 4) == -1); /* Missing delivery/release is terminal. */
    test_h4_init(&s);
    CHECK(test_h4_receive(&s, 2) == 0);
    CHECK(test_h4_enqueue(&s, command, sizeof(command)));
    test_h4_init(&s); /* Coordinated transport reset clears partial RX/TX. */
    CHECK(!s.rx.length && !s.count && !s.failed && !s.sent && !s.received);
    receive(&s, event, sizeof(event));
    CHECK(test_h4_uart_events(&s, 31, 31, 32, false));
    CHECK(!test_h4_uart_events(&s, 32, 0, 32, false)); /* Hidden error, queue full. */
    CHECK(s.errors == 1 && !test_h4_pending(&s, &n));
    test_h4_init(&s);
    CHECK(!test_h4_uart_events(&s, 1, 32, 32, false)); /* Full during drain. */
    test_h4_init(&s);
    CHECK(!test_h4_uart_events(&s, 0, 0, 32, true));
    test_h4_init(&s);
    CHECK(!test_h4_uart_events(&s, 0, 0, 0, false));
    printf("PASS bounded-h4 checks=%u\n", checks);
    return 0;
}

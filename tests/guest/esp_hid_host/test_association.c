/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "main/association.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned checks;
#define CHECK(c) do { checks++; if (!(c)) { \
    fprintf(stderr, "policy failed line %d: %s\n", __LINE__, #c); exit(1); \
} } while (0)
int main(void)
{
    TestAssociation s = { 0 };
    const uint8_t peer[6] = { 2, 0, 0, 0, 0, 5 }, zero[6] = { 0 };
    uint8_t address[6];
    uint32_t token;
    char command;
    CHECK(test_association_begin(&s, peer, 100, 10) == 1);
    CHECK(!test_association_begin(&s, peer, 101, 10));
    CHECK(!test_association_reply(&s, 1, 101, 10, address) && !s.pending);
    CHECK(test_association_begin(&s, peer, 102, 10) == 2);
    CHECK(!test_association_reply(&s, 3, 102, 10, address) && s.pending);
    test_association_clear(&s); /* Failed OPEN/AUTH without CLOSE. */
    CHECK(!s.pending && !memcmp(s.address, zero, 6));
    CHECK(!test_association_reply(&s, 2, 102, 10, address));
    CHECK(test_association_begin(&s, peer, 103, 10) == 3);
    CHECK(!test_association_reply(&s, 2, 104, 10, address)); /* Old UART command. */
    CHECK(test_association_reply(&s, 3, 104, 10, address) && !memcmp(address, peer, 6));
    CHECK(!test_association_reply(&s, 3, 104, 10, address));
    CHECK(test_association_begin(&s, peer, UINT32_MAX - 5, 10) == 4);
    CHECK(!test_association_reply(&s, 4, 4, 10, address) && !s.pending); /* Wrap/expiry. */
    CHECK(test_association_begin(&s, peer, 0, 10) == 5);
    CHECK(test_association_reply(&s, 5, 9, 10, address));
    s.sequence = UINT32_MAX;
    CHECK(test_association_begin(&s, peer, 0, 10) == 1);
    CHECK(!test_association_reply(&s, 1, 0, 0, address) && !s.pending);
    CHECK(test_association_begin(&s, peer, 1, 10) == 2);
    CHECK(test_association_begin(&s, peer, 11, 10) == 3); /* Expired prior CFM. */
    CHECK(!test_association_reply(&s, 2, 11, 10, address));
    CHECK(test_association_command("c 123", &command, &token) && command == 'c' && token == 123);
    CHECK(test_association_command("r 4294967295", &command, &token) && command == 'r' && token == UINT32_MAX);
    const char *bad[] = { "", "c", "c ", "c 0", "c -1", "c 1x", "c 4294967296",
                          "r 99999999999999999999999999", "x 1", "cc 1", "c 1 2" };
    for (unsigned i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        CHECK(!test_association_command(bad[i], &command, &token));
    }
    printf("PASS association-policy checks=%u\n", checks);
    return 0;
}

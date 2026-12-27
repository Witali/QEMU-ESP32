/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef TEST_ASSOCIATION_H
#define TEST_ASSOCIATION_H
#include <stdbool.h>
#include <stdint.h>

/* Interaction bookkeeping only, never a pairing/security implementation.
 * Caller serializes operations; times are unsigned ticks, lifetime <2^31. */
typedef struct TestAssociation {
    uint32_t sequence, attempt, started;
    uint8_t address[6];
    bool pending;
} TestAssociation;
void test_association_clear(TestAssociation *s);
uint32_t test_association_begin(TestAssociation *s, const uint8_t address[6], uint32_t now,
                                uint32_t lifetime);
bool test_association_reply(TestAssociation *s, uint32_t attempt, uint32_t now,
                            uint32_t lifetime, uint8_t address[6]);
bool test_association_command(const char *line, char *command, uint32_t *attempt);
#endif

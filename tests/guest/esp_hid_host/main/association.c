/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "association.h"
#include <string.h>

void test_association_clear(TestAssociation *s)
{
    s->pending = false;
    s->attempt = s->started = 0;
    memset(s->address, 0, sizeof(s->address));
}

uint32_t test_association_begin(TestAssociation *s, const uint8_t address[6], uint32_t now,
                                uint32_t lifetime)
{
    if (s->pending && (!lifetime || now - s->started >= lifetime)) {
        test_association_clear(s);
    }
    if (!lifetime) { return 0; }
    if (s->pending) {
        /* Unexpected overlapping requests fail closed and invalidate both
         * the previous prompt and any delayed reply to it. */
        test_association_clear(s);
        return 0;
    }
    if (!++s->sequence) { s->sequence++; }
    s->attempt = s->sequence;
    s->started = now;
    s->pending = true;
    memcpy(s->address, address, sizeof(s->address));
    return s->attempt;
}

bool test_association_reply(TestAssociation *s, uint32_t attempt, uint32_t now,
                            uint32_t lifetime, uint8_t address[6])
{
    if (!s->pending) { return false; }
    if (!lifetime || now - s->started >= lifetime) {
        test_association_clear(s);
        return false;
    }
    if (attempt != s->attempt) { return false; }
    memcpy(address, s->address, sizeof(s->address));
    test_association_clear(s);
    return true;
}

bool test_association_command(const char *line, char *command, uint32_t *attempt)
{
    uint32_t value = 0;
    if ((line[0] != 'c' && line[0] != 'r') || line[1] != ' ' ||
        line[2] < '0' || line[2] > '9') { return false; }
    for (unsigned i = 2; line[i]; i++) {
        unsigned digit = (unsigned char)line[i] - '0';
        if (digit > 9 || value > (UINT32_MAX - digit) / 10) { return false; }
        value = value * 10 + digit;
    }
    if (!value) { return false; }
    *command = line[0];
    *attempt = value;
    return true;
}

/*
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Classic ESP32 LX6 double-precision assist. These instructions operate on
 * integer words and per-core state. See docs/ESP32_LX6_F64.md for the
 * hardware-derived rules and the limits of the measurements.
 */
#include "qemu/osdep.h"
#include "cpu.h"
#include "exec/helper-proto.h"
#include "qemu/bitops.h"
#include "qemu/host-utils.h"

#define DFP_EXP      0x7ffu
#define DFP_FRAC_HI  0xfffffu
#define DFP_SIGN     (1u << 11)
#define DFP_DEN_S    (1u << 12)
#define DFP_DEN_T    (1u << 13)
#define DFP_KEEP_S   (1u << 14)
#define DFP_KEEP_T   (1u << 15)
#define DFP_CARRY0   (1u << 18)
#define DFP_CARRY1   (1u << 19)
#define DFP_WIDE     (1u << 21)
#define DFP_RANGE    (1u << 22)
#define DFP_ZERO     (1u << 27)
#define DFP_INF      (1u << 28)
#define DFP_NAN      (1u << 29)
#define DFP_SHORT    (1u << 30)
#define DFP_SPECIAL  (1u << 31)

static uint64_t dfp_pair(uint32_t hi, uint32_t lo)
{
    return ((uint64_t)hi << 32) | lo;
}

static uint64_t dfp_get_r(CPUXtensaState *env)
{
    return dfp_pair(env->uregs[F64R_HI], env->uregs[F64R_LO]);
}

static void dfp_set_r(CPUXtensaState *env, uint64_t value)
{
    env->uregs[F64R_HI] = value >> 32;
    env->uregs[F64R_LO] = value;
}

uint32_t HELPER(f64cmpl)(CPUXtensaState *env, uint32_t s, uint32_t t)
{
    uint32_t flags = (s == 0) | ((t == 0) << 1) | ((s < t) << 2) |
                     ((s == t) << 3) | ((s <= t) << 4) | (!(s | t) << 5);

    env->uregs[F64S] = flags;
    return flags;
}

typedef struct DfpOperand {
    uint32_t magnitude;
    uint32_t fraction;
    int exponent;
    bool negative, zero, denormal, nan, power;
} DfpOperand;

static DfpOperand dfp_operand(uint32_t high, bool low_zero)
{
    DfpOperand a;

    a.magnitude = high & 0x7fffffff;
    a.fraction = high & DFP_FRAC_HI;
    a.exponent = a.magnitude >> 20;
    a.negative = high >> 31;
    a.zero = !a.magnitude && low_zero;
    a.denormal = !a.exponent && !a.zero;
    a.nan = a.exponent == DFP_EXP && (a.fraction || !low_zero);
    a.power = a.exponent && a.exponent != DFP_EXP && !a.fraction && low_zero;
    return a;
}

static bool dfp_compare(DfpOperand a, DfpOperand b, bool lt, bool eq,
                        unsigned op)
{
    bool zeros = a.zero && b.zero;
    bool same = (eq && a.negative == b.negative) || zeros;
    bool less = !zeros && (a.negative != b.negative ? a.negative :
                           a.negative ? !lt && !eq : lt);

    if (a.nan || b.nan) {
        return op == 10;
    }
    switch (op) {
    case 5:
        return less;
    case 6:
        return less || same;
    case 7:
        return same;
    case 8:
        return !(less || same);
    case 9:
        return !less;
    case 10:
        return !same;
    default:
        g_assert_not_reached();
    }
}

uint32_t HELPER(f64cmph)(CPUXtensaState *env, uint32_t s, uint32_t t,
                         uint32_t op)
{
    /* Low-word classification comes from F64CMPL or an explicit WUR. */
    uint32_t low = env->uregs[F64S];
    DfpOperand a = dfp_operand(s, low & 1);
    DfpOperand b = dfp_operand(t, low & 2);
    bool lt = a.magnitude < b.magnitude ||
              (a.magnitude == b.magnitude && (low & 4));
    bool eq = a.magnitude == b.magnitude && (low & 8);
    bool frac_lt = a.fraction < b.fraction ||
                   (a.fraction == b.fraction && (low & 4));
    bool sub = a.negative ^ b.negative ^ (op == 0);
    bool sign = lt ? b.negative ^ (op == 0) : a.negative;
    bool den = a.denormal || b.denormal;
    bool nan = a.nan || b.nan;
    bool max_s = a.exponent == DFP_EXP;
    bool max_t = b.exponent == DFP_EXP;
    int diff = abs(a.exponent - b.exponent);
    int sum = a.exponent + b.exponent;
    int exp, shift;
    uint32_t special = 0;
    uint32_t flags = (a.denormal ? DFP_DEN_S : 0) |
                     (b.denormal ? DFP_DEN_T : 0) |
                     (!lt && (diff >= 64 || b.zero) ? DFP_KEEP_S : 0) |
                     (lt && (diff >= 64 || a.zero) ? DFP_KEEP_T : 0) |
                     ((!lt && !eq && !max_s) << 16) | (sub << 17) |
                     ((sub && diff <= 1) << 20) |
                     (diff >= 32 ? DFP_WIDE : 0) |
                     (lt && diff >= 1023 ? DFP_RANGE : 0);

    if (op == 1 || op == 3) {
        sign = a.negative ^ b.negative;
    } else if (eq && sub) {
        sign = false;
    }

    /* The low two selector bits choose the exponent and shift datapath
     * even for predicate selectors. Higher bits also select the GPR result.
     */
    switch (op & 3) {
    case 0:
        exp = MAX(a.exponent, b.exponent);
        shift = (diff - (a.denormal ^ b.denormal)) & 31;
        if (nan || (max_s && max_t && sub)) {
            special = DFP_NAN | (eq && sub ? DFP_ZERO : 0);
        } else if (max_s || max_t) {
            special = DFP_INF;
        } else if ((a.zero && b.zero) || (eq && sub)) {
            special = DFP_ZERO;
        } else if (flags & DFP_KEEP_S) {
            special = DFP_SHORT;
        } else if ((flags & DFP_KEEP_T) || (a.denormal && b.denormal)) {
            special = DFP_SPECIAL;
        }
        break;
    case 1:
        exp = sum - 1023;
        shift = 20;
        if (op == 1) {
            flags &= ~(DFP_KEEP_T | DFP_WIDE | DFP_RANGE);
            flags |= (a.power ? DFP_KEEP_T : 0) |
                     (!den && !(exp & DFP_EXP) ? DFP_WIDE : 0) |
                     (den || sum <= 1023 || sum >= 3071 ? DFP_RANGE : 0);
        }
        if (nan) {
            special = DFP_NAN;
        } else if (sum < 960 || a.zero || b.zero) {
            special = DFP_ZERO;
        } else if (sum >= 3071 || max_s || max_t) {
            special = DFP_INF;
        } else if (b.power) {
            special = DFP_SHORT;
        } else if (a.power) {
            special = DFP_SPECIAL;
        }
        break;
    case 2:
        exp = (a.exponent + 1023) / 2;
        shift = 31 + (a.exponent & 1);
        if (a.zero) {
            special = DFP_ZERO;
        } else if (a.negative || a.nan) {
            special = DFP_NAN;
        } else if (max_s) {
            special = DFP_INF;
        } else if (a.denormal) {
            special = DFP_SPECIAL;
        }
        break;
    default:
        exp = a.exponent - b.exponent + 1023 - frac_lt;
        shift = 54 + frac_lt;
        if (nan || (max_s && max_t) || (a.zero && b.zero)) {
            special = DFP_NAN;
        } else if (b.zero || max_s || exp >= 2047) {
            special = DFP_INF;
        } else if (a.zero || max_t || exp < -53) {
            special = DFP_ZERO;
        } else if (b.power) {
            special = DFP_SHORT;
        } else if (den || exp <= 0) {
            special = DFP_SPECIAL;
        }
        break;
    }

    env->sregs[SAR] = shift;
    dfp_set_r(env, 0);
    flags |= (exp & DFP_EXP) | (sign ? DFP_SIGN : 0);
    if (special) {
        flags |= DFP_SPECIAL | special;
        if (special & (DFP_ZERO | DFP_INF | DFP_NAN)) {
            flags |= DFP_SHORT;
        }
    }
    if (op == 11) {
        /* Classification reads F64S without replacing it. */
        return (flags & ~DFP_EXP) | a.zero | (b.zero << 1) |
               ((max_s && !a.nan) << 2) | ((max_t && !b.nan) << 3) |
               (a.nan << 4) | (b.nan << 5) | ((lt || eq) << 6);
    }
    env->uregs[F64S] = flags;
    if (op >= 5 && op <= 10) {
        return dfp_compare(a, b, lt, eq, op);
    }
    return flags;
}

uint32_t HELPER(f64norm)(CPUXtensaState *env, uint32_t s, uint32_t t,
                         uint32_t op)
{
    int n = clz64(dfp_pair(s & 0x1fffff, t)) - 11;
    uint32_t flags = env->uregs[F64S];
    int exp = flags & DFP_EXP;
    int shift = op ? n : MIN(exp - 1, n);

    env->sregs[SAR] = 32 - (shift & 31);
    if (op) {
        return n;
    }
    flags &= ~(DFP_EXP | DFP_DEN_S | DFP_CARRY0 | DFP_RANGE);
    flags |= exp > n ? exp - n : DFP_DEN_S;
    if (n >= 32 && exp > 32) {
        flags |= DFP_RANGE;
    }
    if (!n && (t & 1) && !(flags & DFP_CARRY1)) {
        flags |= DFP_CARRY0;
    }
    env->uregs[F64S] = flags;
    return flags;
}

uint32_t HELPER(f64addsub)(CPUXtensaState *env, uint32_t t, uint32_t s,
                           uint32_t op)
{
    bool sub = op & 8;
    int bit = 18 + extract32(op, 2, 1);
    uint32_t flags = env->uregs[F64S];
    unsigned carry = op & 1 ? sub : extract32(flags, bit, 1);
    uint64_t sum = op & 2 ? 0 : t;

    sum += sub ? ~s : s;
    sum += carry;
    env->uregs[F64S] = deposit32(flags, bit, 1, sum >> 32);
    return sum;
}

uint32_t HELPER(f64iter)(CPUXtensaState *env, uint32_t r, uint32_t s,
                         uint32_t t, uint32_t op)
{
    uint32_t flags = env->uregs[F64S];
    uint64_t rem = dfp_get_r(env);
    uint64_t divisor = dfp_pair(s, t);
    unsigned mode = op & 3;
    bool high = false, carry = false, take;

    if (!(op & 4)) {
        high = rem >> 63;
        rem <<= 1;
    }
    if (mode == 0) {
        divisor |= flags >> 1;
        carry = divisor == UINT64_MAX && (flags & 1);
        divisor += flags & 1;
    } else if (mode == 1) {
        divisor |= (uint64_t)flags << 31;
    }
    take = (rem >= divisor && !carry) ^ high;
    dfp_set_r(env, take ? rem - divisor : rem);
    if (mode == 2) {
        env->uregs[F64S] = (flags << 1) | take;
    } else {
        env->uregs[F64S] = ror32(flags, 1);
        if (take) {
            r = (mode == 1 ? s : t) | flags;
        }
    }
    return r;
}

uint32_t HELPER(f64rnd)(CPUXtensaState *env, uint32_t s, uint32_t t,
                        uint32_t op)
{
    uint32_t flags = env->uregs[F64S];
    uint64_t sign = (uint64_t)(flags & DFP_SIGN) << 52;
    uint64_t value = dfp_pair(s, t);
    uint64_t rem = dfp_get_r(env);
    int exp = flags & DFP_EXP;
    int shift = op == 0;
    bool increment;

    if (flags & DFP_NAN) {
        value = UINT64_C(0x7fff000000000000);
    } else if (flags & DFP_ZERO) {
        value = sign;
    } else if (flags & DFP_INF) {
        value = sign | (UINT64_C(0x7ff) << 52);
    } else {
        if (op == 1) {
            shift = s & 0x200000 ? 1 : s & 0x100000 ? 0 : -1;
            exp = shift < 0 && exp <= 1 ? 2047 : exp + shift;
        }
        /* Include the first discarded bit, the retained LSB and sticky
         * bits from the remainder. Apply any carry after packing.
         */
        if (shift > 0) {
            increment = (value & 1) && ((value & 2) || rem);
            value >>= 1;
        } else if (shift < 0) {
            increment = (rem & (UINT64_C(1) << 62)) &&
                        (rem & ~(UINT64_C(1) << 62));
            value = (value << 1) | (rem >> 63);
        } else {
            increment = (rem >> 63) && ((value & 1) || (rem << 1));
        }
        value = extract64(value, 0, 52) + increment + ((uint64_t)exp << 52);
        if ((value >> 52) >= 2047) {
            value = UINT64_C(0x7ff) << 52;
        }
        value |= sign;
    }
    dfp_set_r(env, value);
    return value >> 32;
}

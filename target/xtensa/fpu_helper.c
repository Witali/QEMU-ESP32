/*
 * Copyright (c) 2011 - 2019, Max Filippov, Open Source and Linux Lab.
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *     * Redistributions of source code must retain the above copyright
 *       notice, this list of conditions and the following disclaimer.
 *     * Redistributions in binary form must reproduce the above copyright
 *       notice, this list of conditions and the following disclaimer in the
 *       documentation and/or other materials provided with the distribution.
 *     * Neither the name of the Open Source and Linux Lab nor the
 *       names of its contributors may be used to endorse or promote products
 *       derived from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY
 * DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 * LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND
 * ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
 * SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "qemu/osdep.h"
#include "qemu/log.h"
#include "cpu.h"
#include "exec/helper-proto.h"
#include "qemu/host-utils.h"
#include "exec/exec-all.h"
#include "fpu/softfloat.h"

enum {
    XTENSA_FP_I = 0x1,
    XTENSA_FP_U = 0x2,
    XTENSA_FP_O = 0x4,
    XTENSA_FP_Z = 0x8,
    XTENSA_FP_V = 0x10,
};

enum {
    XTENSA_FCR_FLAGS_SHIFT = 2,
    XTENSA_FSR_FLAGS_SHIFT = 7,
};

static const struct {
    uint32_t xtensa_fp_flag;
    int softfloat_fp_flag;
} xtensa_fp_flag_map[] = {
    { XTENSA_FP_I, float_flag_inexact, },
    { XTENSA_FP_U, float_flag_underflow, },
    { XTENSA_FP_O, float_flag_overflow, },
    { XTENSA_FP_Z, float_flag_divbyzero, },
    { XTENSA_FP_V, float_flag_invalid, },
};

void xtensa_use_first_nan(CPUXtensaState *env, bool use_first)
{
    set_use_first_nan(use_first, &env->fp_status);
    set_float_2nan_prop_rule(use_first ? float_2nan_prop_ab : float_2nan_prop_ba,
                             &env->fp_status);
}

void HELPER(wur_fpu2k_fcr)(CPUXtensaState *env, uint32_t v)
{
    static const int rounding_mode[] = {
        float_round_nearest_even,
        float_round_to_zero,
        float_round_up,
        float_round_down,
    };

    env->uregs[FCR] = v & 0xfffff07f;
    set_float_rounding_mode(rounding_mode[v & 3], &env->fp_status);
}

void HELPER(wur_fpu_fcr)(CPUXtensaState *env, uint32_t v)
{
    static const int rounding_mode[] = {
        float_round_nearest_even,
        float_round_to_zero,
        float_round_up,
        float_round_down,
    };

    if (v & 0xfffff000) {
        qemu_log_mask(LOG_GUEST_ERROR,
                      "MBZ field of FCR is written non-zero: %08x\n", v);
    }
    env->uregs[FCR] = v & 0x0000007f;
    set_float_rounding_mode(rounding_mode[v & 3], &env->fp_status);
}

void HELPER(wur_fpu_fsr)(CPUXtensaState *env, uint32_t v)
{
    uint32_t flags = v >> XTENSA_FSR_FLAGS_SHIFT;
    int fef = 0;
    unsigned i;

    if (v & 0xfffff000) {
        qemu_log_mask(LOG_GUEST_ERROR,
                      "MBZ field of FSR is written non-zero: %08x\n", v);
    }
    env->uregs[FSR] = v & 0x00000f80;
    for (i = 0; i < ARRAY_SIZE(xtensa_fp_flag_map); ++i) {
        if (flags & xtensa_fp_flag_map[i].xtensa_fp_flag) {
            fef |= xtensa_fp_flag_map[i].softfloat_fp_flag;
        }
    }
    set_float_exception_flags(fef, &env->fp_status);
}

uint32_t HELPER(rur_fpu_fsr)(CPUXtensaState *env)
{
    uint32_t flags = 0;
    int fef = get_float_exception_flags(&env->fp_status);
    unsigned i;

    for (i = 0; i < ARRAY_SIZE(xtensa_fp_flag_map); ++i) {
        if (fef & xtensa_fp_flag_map[i].softfloat_fp_flag) {
            flags |= xtensa_fp_flag_map[i].xtensa_fp_flag;
        }
    }
    env->uregs[FSR] = flags << XTENSA_FSR_FLAGS_SHIFT;
    return flags << XTENSA_FSR_FLAGS_SHIFT;
}

float64 HELPER(abs_d)(float64 v)
{
    return float64_abs(v);
}

float32 HELPER(abs_s)(float32 v)
{
    return float32_abs(v);
}

float64 HELPER(neg_d)(float64 v)
{
    return float64_chs(v);
}

float32 HELPER(neg_s)(float32 v)
{
    return float32_chs(v);
}

float32 HELPER(fpu2k_add_s)(CPUXtensaState *env, float32 a, float32 b)
{
    return float32_add(a, b, &env->fp_status);
}

float32 HELPER(fpu2k_sub_s)(CPUXtensaState *env, float32 a, float32 b)
{
    return float32_sub(a, b, &env->fp_status);
}

float32 HELPER(fpu2k_mul_s)(CPUXtensaState *env, float32 a, float32 b)
{
    return float32_mul(a, b, &env->fp_status);
}

float32 HELPER(fpu2k_madd_s)(CPUXtensaState *env,
                             float32 a, float32 b, float32 c)
{
    return float32_muladd(b, c, a, 0, &env->fp_status);
}

float32 HELPER(fpu2k_msub_s)(CPUXtensaState *env,
                             float32 a, float32 b, float32 c)
{
    return float32_muladd(b, c, a, float_muladd_negate_product,
                          &env->fp_status);
}

float64 HELPER(add_d)(CPUXtensaState *env, float64 a, float64 b)
{
    xtensa_use_first_nan(env, true);
    return float64_add(a, b, &env->fp_status);
}

float32 HELPER(add_s)(CPUXtensaState *env, float32 a, float32 b)
{
    xtensa_use_first_nan(env, env->config->use_first_nan);
    return float32_add(a, b, &env->fp_status);
}

float64 HELPER(sub_d)(CPUXtensaState *env, float64 a, float64 b)
{
    xtensa_use_first_nan(env, true);
    return float64_sub(a, b, &env->fp_status);
}

float32 HELPER(sub_s)(CPUXtensaState *env, float32 a, float32 b)
{
    xtensa_use_first_nan(env, env->config->use_first_nan);
    return float32_sub(a, b, &env->fp_status);
}

float64 HELPER(mul_d)(CPUXtensaState *env, float64 a, float64 b)
{
    xtensa_use_first_nan(env, true);
    return float64_mul(a, b, &env->fp_status);
}

float32 HELPER(mul_s)(CPUXtensaState *env, float32 a, float32 b)
{
    xtensa_use_first_nan(env, env->config->use_first_nan);
    return float32_mul(a, b, &env->fp_status);
}

float64 HELPER(madd_d)(CPUXtensaState *env, float64 a, float64 b, float64 c)
{
    xtensa_use_first_nan(env, env->config->use_first_nan);
    return float64_muladd(b, c, a, 0, &env->fp_status);
}

float32 HELPER(madd_s)(CPUXtensaState *env, float32 a, float32 b, float32 c)
{
    xtensa_use_first_nan(env, env->config->use_first_nan);
    return float32_muladd(b, c, a, 0, &env->fp_status);
}

float64 HELPER(msub_d)(CPUXtensaState *env, float64 a, float64 b, float64 c)
{
    xtensa_use_first_nan(env, env->config->use_first_nan);
    return float64_muladd(b, c, a, float_muladd_negate_product,
                          &env->fp_status);
}

float32 HELPER(msub_s)(CPUXtensaState *env, float32 a, float32 b, float32 c)
{
    xtensa_use_first_nan(env, env->config->use_first_nan);
    return float32_muladd(b, c, a, float_muladd_negate_product,
                          &env->fp_status);
}

float64 HELPER(mkdadj_d)(CPUXtensaState *env, float64 a, float64 b)
{
    xtensa_use_first_nan(env, true);
    return float64_div(b, a, &env->fp_status);
}

/* Xtensa ISA, Divide and Square Root Sequences. Keep all intermediate
 * state in the guest FP registers, including across spills and TB exits.
 */
static int single_exponent(float32 v)
{
    uint32_t mag = float32_abs(v);

    /* Nonzero finite operands only. */
    return mag >> 23 ? (int)(mag >> 23) - 127 : -118 - clz32(mag);
}

static float32 narrow_s(float32 v)
{
    uint32_t sign = v & 0x80000000u;
    uint32_t mag = float32_abs(v);
    int exp;

    if (!mag) {
        return sign | 0x40000000;
    }
    if (mag >= 0x7f800000) {
        return sign | float32_one | (mag & 0x7fffff);
    }
    exp = single_exponent(v);
    if (exp < -126) {
        mag <<= -126 - exp;
    }
    return sign | ((127u + (exp & 1)) << 23) | (mag & 0x7fffff);
}

float32 HELPER(nexp01_s)(float32 v)
{
    return float32_chs(narrow_s(v));
}

float32 HELPER(addexp_s)(float32 r, float32 s)
{
    unsigned exponent = ((r >> 23) + (s >> 23) - 127) & 255;

    return ((r ^ s) & 0x80000000u) | (exponent << 23) | (r & 0x7fffff);
}

/* The ISA specifies refinement accuracy, but no table contents. Quantize
 * a SoftFloat estimate to ten significant bits, retaining the exact
 * operation's flags for RECIP0 and RSQRT0 only. */
float32 HELPER(fp_seed_s)(CPUXtensaState *env, float32 s, uint32_t op)
{
    float_status st = env->fp_status;
    bool root = op & XTENSA_SEED_RSQRT;
    bool narrow = op & XTENSA_SEED_NARROW;
    float32 value;

    set_float_exception_flags(0, &st);
    if (narrow) {
        s = narrow_s(s);
        if (root) {
            s = float32_abs(s);
        }
        set_float_rounding_mode(float_round_nearest_even, &st);
    }
    if (root) {
        float64 x = float32_to_float64(s, &st);
        float64 y = float64_div(float64_one, float64_sqrt(x, &st), &st);

        value = float64_to_float32(y, &st);
    } else {
        value = float32_div(float32_one, s, &st);
    }
    if (!narrow) {
        float_raise(get_float_exception_flags(&st), &env->fp_status);
    }
    if (float32_is_normal(value)) {
        uint32_t rounded = (value + 0x1fff + ((value >> 14) & 1)) & ~0x3fffu;

        if (!float32_is_infinity(rounded)) {
            return rounded;
        }
    }
    return value;
}

float32 HELPER(maddn_s)(CPUXtensaState *env, float32 r, float32 s, float32 t)
{
    float_status st = env->fp_status;

    set_float_rounding_mode(float_round_nearest_even, &st);
    return float32_muladd(s, t, r, 0, &st);
}

/* The two sign/exponent fields are architectural. The encoding within
 * them is implementation-specific. The model splits a signed ten-bit
 * exponent correction across the high five bits of each exponent,
 * reserving codes outside [-276, 276] for exceptional results. */
enum {
    ADJ_ZERO = 300,
    ADJ_NEG_ZERO,
    ADJ_INF,
    ADJ_NEG_INF,
    ADJ_NAN,
};

static float32 pack_adjustment(unsigned code)
{
    unsigned high = (127 + ((code >> 5) & 31) * 8) & 255;
    unsigned low = (127 + (code & 31) * 8) & 255;

    return (high << 23) | (low << 14);
}

static float32 special_adjustment(CPUXtensaState *env, float32 result,
                                  float_status *st)
{
    float_raise(get_float_exception_flags(st) &
                (float_flag_invalid | float_flag_divbyzero), &env->fp_status);
    if (float32_is_any_nan(result)) {
        return pack_adjustment(ADJ_NAN);
    }
    return pack_adjustment((float32_is_zero(result) ? ADJ_ZERO : ADJ_INF)
                           + float32_is_neg(result));
}

float32 HELPER(mkdadj_s)(CPUXtensaState *env, float32 b, float32 a)
{
    if (float32_is_zero(a) || float32_is_zero(b) ||
        float32_abs(a) >= 0x7f800000 || float32_abs(b) >= 0x7f800000) {
        float_status st = env->fp_status;

        set_float_exception_flags(0, &st);
        return special_adjustment(env, float32_div(a, b, &st), &st);
    }
    return pack_adjustment((single_exponent(a) & ~1) -
                           (single_exponent(b) & ~1));
}

float32 HELPER(mksadj_s)(CPUXtensaState *env, float32 v)
{
    if (float32_is_zero(v) || float32_is_neg(v) ||
        float32_is_infinity(v) || float32_is_any_nan(v)) {
        float_status st = env->fp_status;

        set_float_exception_flags(0, &st);
        return special_adjustment(env, float32_sqrt(v, &st), &st);
    }
    return pack_adjustment((single_exponent(v) & ~1) / 2);
}

static unsigned unpack_adjustment(float32 *operand)
{
    /* The reduced quotient, reciprocal and half reciprocal square root
     * all fit the biased exponent interval [124, 131]. */
    unsigned exp = ((*operand >> 23) - 124) & 255;

    *operand = deposit32(*operand, 23, 8, 124 + (exp & 7));
    return exp >> 3;
}

float32 HELPER(divn_s)(CPUXtensaState *env, float32 r, float32 s, float32 t)
{
    unsigned code = unpack_adjustment(&r) | (unpack_adjustment(&t) << 5);
    int scale = sextract32(code, 0, 10);
    float_status st = env->fp_status;
    float64 a, b, c, sum;
    float32 result;

    switch (code) {
    case ADJ_ZERO:
        return 0;
    case ADJ_NEG_ZERO:
        return 0x80000000u;
    case ADJ_INF:
        return 0x7f800000;
    case ADJ_NEG_INF:
        return 0xff800000;
    case ADJ_NAN:
        return 0x7fc00000;
    }

    /* Round to odd in the wider format to preserve sticky information
     * through scaling. Only the final conversion rounds to guest precision,
     * including when the result is subnormal. */
    set_float_exception_flags(0, &st);
    set_float_rounding_mode(float_round_to_odd, &st);
    a = float32_to_float64(r, &st);
    b = float32_to_float64(s, &st);
    c = float32_to_float64(t, &st);
    sum = float64_muladd(b, c, a, 0, &st);
    sum = float64_scalbn(sum, scale, &st);
    set_float_rounding_mode(get_float_rounding_mode(&env->fp_status), &st);
    result = float64_to_float32(sum, &st);
    float_raise(get_float_exception_flags(&st) &
                (float_flag_overflow | float_flag_underflow | float_flag_inexact),
                &env->fp_status);
    return result;
}

float64 HELPER(mksadj_d)(CPUXtensaState *env, float64 v)
{
    xtensa_use_first_nan(env, true);
    return float64_sqrt(v, &env->fp_status);
}

uint32_t HELPER(ftoi_d)(CPUXtensaState *env, float64 v,
                        uint32_t rounding_mode, uint32_t scale)
{
    float_status fp_status = env->fp_status;
    uint32_t res;

    set_float_rounding_mode(rounding_mode, &fp_status);
    res = float64_to_int32(float64_scalbn(v, scale, &fp_status), &fp_status);
    set_float_exception_flags(get_float_exception_flags(&fp_status),
                              &env->fp_status);
    return res;
}

uint32_t HELPER(ftoi_s)(CPUXtensaState *env, float32 v,
                        uint32_t rounding_mode, uint32_t scale)
{
    float_status fp_status = env->fp_status;
    uint32_t res;

    set_float_rounding_mode(rounding_mode, &fp_status);
    res = float32_to_int32(float32_scalbn(v, scale, &fp_status), &fp_status);
    set_float_exception_flags(get_float_exception_flags(&fp_status),
                              &env->fp_status);
    return res;
}

uint32_t HELPER(ftoui_d)(CPUXtensaState *env, float64 v,
                         uint32_t rounding_mode, uint32_t scale)
{
    float_status fp_status = env->fp_status;
    float64 res;
    uint32_t rv;

    set_float_rounding_mode(rounding_mode, &fp_status);

    res = float64_scalbn(v, scale, &fp_status);

    if (float64_is_neg(v) && !float64_is_any_nan(v)) {
        set_float_exception_flags(float_flag_invalid, &fp_status);
        rv = float64_to_int32(res, &fp_status);
    } else {
        rv = float64_to_uint32(res, &fp_status);
    }
    set_float_exception_flags(get_float_exception_flags(&fp_status),
                              &env->fp_status);
    return rv;
}

uint32_t HELPER(ftoui_s)(CPUXtensaState *env, float32 v,
                         uint32_t rounding_mode, uint32_t scale)
{
    float_status fp_status = env->fp_status;
    float32 res;
    uint32_t rv;

    set_float_rounding_mode(rounding_mode, &fp_status);

    res = float32_scalbn(v, scale, &fp_status);

    if (float32_is_neg(v) && !float32_is_any_nan(v)) {
        rv = float32_to_int32(res, &fp_status);
        if (rv) {
            set_float_exception_flags(float_flag_invalid, &fp_status);
        }
    } else {
        rv = float32_to_uint32(res, &fp_status);
    }
    set_float_exception_flags(get_float_exception_flags(&fp_status),
                              &env->fp_status);
    return rv;
}

float64 HELPER(itof_d)(CPUXtensaState *env, uint32_t v, uint32_t scale)
{
    return float64_scalbn(int32_to_float64(v, &env->fp_status),
                          (int32_t)scale, &env->fp_status);
}

float32 HELPER(itof_s)(CPUXtensaState *env, uint32_t v, uint32_t scale)
{
    return float32_scalbn(int32_to_float32(v, &env->fp_status),
                          (int32_t)scale, &env->fp_status);
}

float64 HELPER(uitof_d)(CPUXtensaState *env, uint32_t v, uint32_t scale)
{
    return float64_scalbn(uint32_to_float64(v, &env->fp_status),
                          (int32_t)scale, &env->fp_status);
}

float32 HELPER(uitof_s)(CPUXtensaState *env, uint32_t v, uint32_t scale)
{
    return float32_scalbn(uint32_to_float32(v, &env->fp_status),
                          (int32_t)scale, &env->fp_status);
}

float64 HELPER(cvtd_s)(CPUXtensaState *env, float32 v)
{
    return float32_to_float64(v, &env->fp_status);
}

float32 HELPER(cvts_d)(CPUXtensaState *env, float64 v)
{
    return float64_to_float32(v, &env->fp_status);
}

uint32_t HELPER(un_d)(CPUXtensaState *env, float64 a, float64 b)
{
    return float64_unordered_quiet(a, b, &env->fp_status);
}

uint32_t HELPER(un_s)(CPUXtensaState *env, float32 a, float32 b)
{
    return float32_unordered_quiet(a, b, &env->fp_status);
}

uint32_t HELPER(oeq_d)(CPUXtensaState *env, float64 a, float64 b)
{
    return float64_eq_quiet(a, b, &env->fp_status);
}

uint32_t HELPER(oeq_s)(CPUXtensaState *env, float32 a, float32 b)
{
    return float32_eq_quiet(a, b, &env->fp_status);
}

uint32_t HELPER(ueq_d)(CPUXtensaState *env, float64 a, float64 b)
{
    FloatRelation v = float64_compare_quiet(a, b, &env->fp_status);

    return v == float_relation_equal ||
           v == float_relation_unordered;
}

uint32_t HELPER(ueq_s)(CPUXtensaState *env, float32 a, float32 b)
{
    FloatRelation v = float32_compare_quiet(a, b, &env->fp_status);

    return v == float_relation_equal ||
           v == float_relation_unordered;
}

uint32_t HELPER(olt_d)(CPUXtensaState *env, float64 a, float64 b)
{
    return float64_lt(a, b, &env->fp_status);
}

uint32_t HELPER(olt_s)(CPUXtensaState *env, float32 a, float32 b)
{
    return float32_lt(a, b, &env->fp_status);
}

uint32_t HELPER(ult_d)(CPUXtensaState *env, float64 a, float64 b)
{
    FloatRelation v = float64_compare_quiet(a, b, &env->fp_status);

    return v == float_relation_less ||
           v == float_relation_unordered;
}

uint32_t HELPER(ult_s)(CPUXtensaState *env, float32 a, float32 b)
{
    FloatRelation v = float32_compare_quiet(a, b, &env->fp_status);

    return v == float_relation_less ||
           v == float_relation_unordered;
}

uint32_t HELPER(ole_d)(CPUXtensaState *env, float64 a, float64 b)
{
    return float64_le(a, b, &env->fp_status);
}

uint32_t HELPER(ole_s)(CPUXtensaState *env, float32 a, float32 b)
{
    return float32_le(a, b, &env->fp_status);
}

uint32_t HELPER(ule_d)(CPUXtensaState *env, float64 a, float64 b)
{
    FloatRelation v = float64_compare_quiet(a, b, &env->fp_status);

    return v != float_relation_greater;
}

uint32_t HELPER(ule_s)(CPUXtensaState *env, float32 a, float32 b)
{
    FloatRelation v = float32_compare_quiet(a, b, &env->fp_status);

    return v != float_relation_greater;
}

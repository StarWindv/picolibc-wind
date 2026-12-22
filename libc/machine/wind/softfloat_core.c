/*
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Generic IEEE-754 soft-float arithmetic for RISC-Wind.
 *
 * Only integer operations are used so this file can implement the compiler
 * runtime helpers on a target without floating-point instructions.
 */

#include "softfloat_private.h"

const struct wind_sf_format wind_sf_f32 = { 32, 8, 24, 127, -126, 127 };
const struct wind_sf_format wind_sf_f64 = { 64, 11, 53, 1023, -1022, 1023 };
const struct wind_sf_format wind_sf_f128 = { 128, 15, 113, 16383, -16382, 16383 };

typedef struct {
    uint64_t lo;
    uint64_t hi;
} u128;

typedef struct {
    uint64_t w[4];
} u256;

enum {
    SF_ZERO = 0,
    SF_FINITE = 1,
    SF_INF = 2,
    SF_NAN = 3,
};

struct sf_parts {
    int cls;
    int sign;
    int e;
    u128 sig;
};

#define SF_NOINLINE __attribute__((noinline))

/* ------------------------------------------------------------------ */
/* 128-bit helpers                                                     */
/* ------------------------------------------------------------------ */

static SF_NOINLINE int clz64(uint64_t v)
{
    int n = 0;
    if (v == 0)
        return 64;
    while ((v & 0x8000000000000000ULL) == 0) {
        v <<= 1;
        n++;
    }
    return n;
}

static void u128_zero(u128 *r)
{
    r->lo = 0;
    r->hi = 0;
}

static int u128_is_zero(const u128 *a)
{
    return (a->lo | a->hi) == 0;
}

static SF_NOINLINE int u128_bitlen(const u128 *a)
{
    if (a->hi)
        return 128 - clz64(a->hi);
    if (a->lo)
        return 64 - clz64(a->lo);
    return 0;
}

static int u128_bit(const u128 *a, int i)
{
    if (i < 0 || i >= 128)
        return 0;
    if (i < 64)
        return (int)((a->lo >> i) & 1);
    return (int)((a->hi >> (i - 64)) & 1);
}

static void u128_setbit(u128 *r, int i)
{
    if (i < 0 || i >= 128)
        return;
    if (i < 64)
        r->lo |= (uint64_t)1 << i;
    else
        r->hi |= (uint64_t)1 << (i - 64);
}

static void u128_clearbit(u128 *r, int i)
{
    if (i < 0 || i >= 128)
        return;
    if (i < 64)
        r->lo &= ~((uint64_t)1 << i);
    else
        r->hi &= ~((uint64_t)1 << (i - 64));
}

static SF_NOINLINE void u128_shl(u128 *r, const u128 *a, unsigned n)
{
    uint64_t lo = a->lo;
    uint64_t hi = a->hi;
    if (n >= 128) {
        u128_zero(r);
        return;
    }
    if (n == 0) {
        r->lo = lo;
        r->hi = hi;
    } else if (n >= 64) {
        r->lo = 0;
        r->hi = lo << (n - 64);
    } else {
        r->hi = (hi << n) | (lo >> (64 - n));
        r->lo = lo << n;
    }
}

static SF_NOINLINE void u128_shr(u128 *r, const u128 *a, unsigned n)
{
    uint64_t lo = a->lo;
    uint64_t hi = a->hi;
    if (n >= 128) {
        u128_zero(r);
        return;
    }
    if (n == 0) {
        r->lo = lo;
        r->hi = hi;
    } else if (n >= 64) {
        r->lo = hi >> (n - 64);
        r->hi = 0;
    } else {
        r->lo = (lo >> n) | (hi << (64 - n));
        r->hi = hi >> n;
    }
}

static int u128_ge(const u128 *a, const u128 *b)
{
    if (a->hi != b->hi)
        return a->hi > b->hi;
    return a->lo >= b->lo;
}

static int u128_cmp(const u128 *a, const u128 *b)
{
    if (a->hi != b->hi)
        return a->hi < b->hi ? -1 : 1;
    if (a->lo != b->lo)
        return a->lo < b->lo ? -1 : 1;
    return 0;
}

static void u128_sub(u128 *r, const u128 *a, const u128 *b)
{
    uint64_t borrow = a->lo < b->lo;
    r->lo = a->lo - b->lo;
    r->hi = a->hi - b->hi - borrow;
}

static void u128_copy(u128 *dst, const u128 *src)
{
    dst->lo = src->lo;
    dst->hi = src->hi;
}

/* ------------------------------------------------------------------ */
/* 256-bit helpers                                                     */
/* ------------------------------------------------------------------ */

static void u256_zero(u256 *r)
{
    r->w[0] = 0;
    r->w[1] = 0;
    r->w[2] = 0;
    r->w[3] = 0;
}

static void u256_from_u64(u256 *r, uint64_t v)
{
    r->w[0] = v;
    r->w[1] = 0;
    r->w[2] = 0;
    r->w[3] = 0;
}

static void u256_from_u128(u256 *r, const u128 *a)
{
    r->w[0] = a->lo;
    r->w[1] = a->hi;
    r->w[2] = 0;
    r->w[3] = 0;
}

static void u256_copy(u256 *r, const u256 *a)
{
    r->w[0] = a->w[0];
    r->w[1] = a->w[1];
    r->w[2] = a->w[2];
    r->w[3] = a->w[3];
}

static int u256_is_zero(const u256 *a)
{
    return (a->w[0] | a->w[1] | a->w[2] | a->w[3]) == 0;
}

static SF_NOINLINE int u256_bitlen(const u256 *a)
{
    if (a->w[3])
        return 256 - clz64(a->w[3]);
    if (a->w[2])
        return 192 - clz64(a->w[2]);
    if (a->w[1])
        return 128 - clz64(a->w[1]);
    if (a->w[0])
        return 64 - clz64(a->w[0]);
    return 0;
}

static int u256_bit(const u256 *a, int i)
{
    if (i < 0 || i >= 256)
        return 0;
    return (int)((a->w[i >> 6] >> (i & 63)) & 1);
}

static SF_NOINLINE int u256_bits_below(const u256 *a, unsigned count)
{
    if (count == 0)
        return 0;
    if (count >= 256)
        return !u256_is_zero(a);
    unsigned full = count >> 6;
    for (unsigned i = 0; i < full && i < 4; ++i) {
        if (a->w[i])
            return 1;
    }
    unsigned rem = count & 63;
    if (rem && full < 4) {
        if (a->w[full] & (((uint64_t)1 << rem) - 1))
            return 1;
    }
    return 0;
}

static SF_NOINLINE void u256_shl(u256 *r, const u256 *a, unsigned n)
{
    if (n >= 256) {
        u256_zero(r);
        return;
    }
    u256 t;
    u256_zero(&t);
    unsigned ws = n >> 6;
    unsigned bs = n & 63;
    for (unsigned i = 0; i < 4; ++i) {
        uint64_t limb = a->w[i];
        if (limb == 0)
            continue;
        unsigned d = i + ws;
        if (d < 4)
            t.w[d] |= limb << bs;
        if (bs && d + 1 < 4)
            t.w[d + 1] |= limb >> (64 - bs);
    }
    u256_copy(r, &t);
}

static SF_NOINLINE void u256_shr(u256 *r, const u256 *a, unsigned n)
{
    if (n >= 256) {
        u256_zero(r);
        return;
    }
    u256 t;
    u256_zero(&t);
    unsigned ws = n >> 6;
    unsigned bs = n & 63;
    for (unsigned i = 0; i < 4; ++i) {
        uint64_t limb = a->w[i];
        if (limb == 0)
            continue;
        if (i < ws)
            continue;
        unsigned d = i - ws;
        t.w[d] |= limb >> bs;
        if (bs && d > 0)
            t.w[d - 1] |= limb << (64 - bs);
    }
    u256_copy(r, &t);
}

static SF_NOINLINE int u256_ge(const u256 *a, const u256 *b)
{
    for (int i = 3; i >= 0; --i) {
        if (a->w[i] != b->w[i])
            return a->w[i] > b->w[i];
    }
    return 1;
}

static SF_NOINLINE void u256_add(u256 *r, const u256 *a, const u256 *b)
{
    u256 t;
    uint64_t carry = 0;
    for (unsigned i = 0; i < 4; ++i) {
        uint64_t s1 = a->w[i] + b->w[i];
        uint64_t c1 = s1 < a->w[i];
        uint64_t s2 = s1 + carry;
        uint64_t c2 = s2 < s1;
        t.w[i] = s2;
        carry = c1 + c2;
    }
    u256_copy(r, &t);
}

static SF_NOINLINE void u256_sub(u256 *r, const u256 *a, const u256 *b)
{
    u256 t;
    uint64_t borrow = 0;
    for (unsigned i = 0; i < 4; ++i) {
        uint64_t d1 = a->w[i] - b->w[i];
        uint64_t b1 = a->w[i] < b->w[i];
        uint64_t d2 = d1 - borrow;
        uint64_t b2 = d1 < borrow;
        t.w[i] = d2;
        borrow = b1 + b2;
    }
    u256_copy(r, &t);
}

static void u256_add1(u256 *r)
{
    u256 one;
    u256_from_u64(&one, 1);
    u256_add(r, r, &one);
}

static SF_NOINLINE void mul64_wide(uint64_t a, uint64_t b, uint64_t *lo_out, uint64_t *hi_out)
{
    uint64_t a0 = (uint32_t)a;
    uint64_t a1 = a >> 32;
    uint64_t b0 = (uint32_t)b;
    uint64_t b1 = b >> 32;
    uint64_t p00 = a0 * b0;
    uint64_t p01 = a0 * b1;
    uint64_t p10 = a1 * b0;
    uint64_t p11 = a1 * b1;
    uint64_t mid = (p00 >> 32) + (uint32_t)p01 + (uint32_t)p10;
    *lo_out = (p00 & 0xffffffffULL) | (mid << 32);
    *hi_out = p11 + (p01 >> 32) + (p10 >> 32) + (mid >> 32);
}

static SF_NOINLINE void u256_add_product(u256 *r, uint64_t a, uint64_t b, unsigned pos)
{
    uint64_t lo, hi;
    mul64_wide(a, b, &lo, &hi);
    uint64_t old = r->w[pos];
    r->w[pos] = old + lo;
    uint64_t carry = r->w[pos] < old;
    unsigned idx = pos + 1;
    if (idx < 4) {
        uint64_t s1 = r->w[idx] + hi;
        uint64_t c1 = s1 < r->w[idx];
        uint64_t s2 = s1 + carry;
        uint64_t c2 = s2 < s1;
        r->w[idx] = s2;
        carry = c1 + c2;
        idx++;
    }
    while (carry && idx < 4) {
        uint64_t s = r->w[idx] + carry;
        carry = s < r->w[idx];
        r->w[idx] = s;
        idx++;
    }
}

static SF_NOINLINE void u128_mul_to_u256(u256 *r, const u128 *a, const u128 *b)
{
    u256 acc;
    u256_zero(&acc);
    if (b->lo) {
        u256_add_product(&acc, a->lo, b->lo, 0);
        u256_add_product(&acc, a->hi, b->lo, 1);
    }
    if (b->hi) {
        u256_add_product(&acc, a->lo, b->hi, 1);
        u256_add_product(&acc, a->hi, b->hi, 2);
    }
    u256_copy(r, &acc);
}

static SF_NOINLINE void round_shift_right(const u256 *in, unsigned r, u256 *out)
{
    if (r == 0) {
        u256_copy(out, in);
        return;
    }
    if (r > 256) {
        u256_zero(out);
        return;
    }
    u256 q;
    u256_shr(&q, in, r);
    int guard = u256_bit(in, (int)r - 1);
    int sticky = u256_bits_below(in, r - 1);
    if (guard && (sticky || (q.w[0] & 1)))
        u256_add1(&q);
    u256_copy(out, &q);
}

/* ------------------------------------------------------------------ */
/* Bit packing / unpacking                                             */
/* ------------------------------------------------------------------ */

static uint64_t get_bits(const uint64_t bits[2], int shift, int width)
{
    uint64_t v;
    if (shift >= 64)
        v = bits[1] >> (shift - 64);
    else {
        v = bits[0] >> shift;
        if (shift + width > 64)
            v |= bits[1] << (64 - shift);
    }
    if (width < 64)
        v &= ((uint64_t)1 << width) - 1;
    return v;
}

static void set_field(uint64_t out[2], int shift, int width, uint64_t val)
{
    if (width < 64)
        val &= ((uint64_t)1 << width) - 1;
    if (shift >= 64) {
        out[1] |= val << (shift - 64);
    } else {
        out[0] |= val << shift;
        if (shift + width > 64)
            out[1] |= val >> (64 - shift);
    }
}

static void put_low_bits(uint64_t out[2], const u128 *v, int width)
{
    out[0] = v->lo;
    out[1] = 0;
    if (width < 64)
        out[0] &= ((uint64_t)1 << width) - 1;
    else if (width > 64)
        out[1] = v->hi & (((uint64_t)1 << (width - 64)) - 1);
}

static void get_low_bits(u128 *r, const uint64_t bits[2], int width)
{
    r->lo = bits[0];
    r->hi = 0;
    if (width < 64)
        r->lo &= ((uint64_t)1 << width) - 1;
    else if (width > 64)
        r->hi = bits[1] & (((uint64_t)1 << (width - 64)) - 1);
}

static void pack_zero(const struct wind_sf_format *fmt, int sign, uint64_t out[2])
{
    out[0] = 0;
    out[1] = 0;
    if (sign)
        set_field(out, fmt->total_bits - 1, 1, 1);
}

static void pack_inf(const struct wind_sf_format *fmt, int sign, uint64_t out[2])
{
    out[0] = 0;
    out[1] = 0;
    uint64_t exp_max = ((uint64_t)1 << fmt->exp_bits) - 1;
    set_field(out, fmt->mant_bits - 1, fmt->exp_bits, exp_max);
    if (sign)
        set_field(out, fmt->total_bits - 1, 1, 1);
}

static void pack_nan(const struct wind_sf_format *fmt, int sign,
                     const u128 *frac_in, uint64_t out[2])
{
    u128 frac = *frac_in;
    u128_setbit(&frac, fmt->mant_bits - 2);
    put_low_bits(out, &frac, fmt->mant_bits - 1);
    uint64_t exp_max = ((uint64_t)1 << fmt->exp_bits) - 1;
    set_field(out, fmt->mant_bits - 1, fmt->exp_bits, exp_max);
    if (sign)
        set_field(out, fmt->total_bits - 1, 1, 1);
}

static void pack_nan_canonical(const struct wind_sf_format *fmt, int sign,
                               uint64_t out[2])
{
    u128 zero;
    u128_zero(&zero);
    pack_nan(fmt, sign, &zero, out);
}

static SF_NOINLINE void unpack(const struct wind_sf_format *fmt,
                               const uint64_t bits[2], struct sf_parts *p)
{
    p->sign = (int)get_bits(bits, fmt->total_bits - 1, 1);
    uint64_t raw_exp = get_bits(bits, fmt->mant_bits - 1, fmt->exp_bits);
    u128 frac;
    get_low_bits(&frac, bits, fmt->mant_bits - 1);
    uint64_t exp_max = ((uint64_t)1 << fmt->exp_bits) - 1;
    if (raw_exp == exp_max) {
        if (u128_is_zero(&frac)) {
            p->cls = SF_INF;
            u128_zero(&p->sig);
            p->e = 0;
        } else {
            p->cls = SF_NAN;
            u128_copy(&p->sig, &frac);
            p->e = 0;
        }
        return;
    }
    if (raw_exp == 0) {
        if (u128_is_zero(&frac)) {
            p->cls = SF_ZERO;
            u128_zero(&p->sig);
            p->e = 0;
            return;
        }
        p->cls = SF_FINITE;
        int k = u128_bitlen(&frac) - 1;
        u128_shl(&p->sig, &frac, (unsigned)((fmt->mant_bits - 1) - k));
        p->e = fmt->emin - 2 * (fmt->mant_bits - 1) + k;
        return;
    }
    p->cls = SF_FINITE;
    u128_copy(&p->sig, &frac);
    u128_setbit(&p->sig, fmt->mant_bits - 1);
    p->e = (int)raw_exp - fmt->bias - (fmt->mant_bits - 1);
}

/* Round sig * 2^e into fmt, round-to-nearest-even. */
static SF_NOINLINE void pack_round(const struct wind_sf_format *fmt, int sign,
                                   const u256 *sig_in, int e_in,
                                   uint64_t out[2])
{
    if (u256_is_zero(sig_in)) {
        pack_zero(fmt, sign, out);
        return;
    }
    int P = fmt->mant_bits;
    int L = u256_bitlen(sig_in);
    int e_top = e_in + L - 1;
    if (e_top > fmt->emax) {
        pack_inf(fmt, sign, out);
        return;
    }
    if (e_top >= fmt->emin) {
        u256 M256;
        if (L < P)
            u256_shl(&M256, sig_in, (unsigned)(P - L));
        else if (L > P)
            round_shift_right(sig_in, (unsigned)(L - P), &M256);
        else
            u256_copy(&M256, sig_in);
        u128 M;
        M.lo = M256.w[0];
        M.hi = M256.w[1];
        if (u128_bit(&M, P)) {
            u128_shr(&M, &M, 1);
            e_top++;
            if (e_top > fmt->emax) {
                pack_inf(fmt, sign, out);
                return;
            }
        }
        u128_clearbit(&M, P - 1);
        put_low_bits(out, &M, P - 1);
        set_field(out, P - 1, fmt->exp_bits, (uint64_t)(e_top + fmt->bias));
        if (sign)
            set_field(out, fmt->total_bits - 1, 1, 1);
        return;
    }
    /* Subnormal or underflow. */
    int q_min = fmt->emin - (P - 1);
    int shift = e_in - q_min;
    u256 M256;
    if (shift >= 0) {
        if (shift >= 256) {
            pack_zero(fmt, sign, out);
            return;
        }
        u256_shl(&M256, sig_in, (unsigned)shift);
    } else {
        unsigned r = (unsigned)(-shift);
        round_shift_right(sig_in, r, &M256);
    }
    u128 M;
    M.lo = M256.w[0];
    M.hi = M256.w[1];
    if (u128_bit(&M, P - 1)) {
        /* Rounded up to the minimum normal value. */
        u128 zero;
        u128_zero(&zero);
        put_low_bits(out, &zero, P - 1);
        set_field(out, P - 1, fmt->exp_bits, 1);
        if (sign)
            set_field(out, fmt->total_bits - 1, 1, 1);
        return;
    }
    if (u128_is_zero(&M)) {
        pack_zero(fmt, sign, out);
        return;
    }
    put_low_bits(out, &M, P - 1);
    if (sign)
        set_field(out, fmt->total_bits - 1, 1, 1);
}

static SF_NOINLINE void make_nan_from_parts(const struct wind_sf_format *fmt,
                                            const struct sf_parts *a,
                                            const struct sf_parts *b,
                                            uint64_t out[2])
{
    const struct sf_parts *p = a->cls == SF_NAN ? a : b;
    if (p && p->cls == SF_NAN)
        pack_nan(fmt, p->sign, &p->sig, out);
    else
        pack_nan_canonical(fmt, 0, out);
}

/* ------------------------------------------------------------------ */
/* Arithmetic                                                          */
/* ------------------------------------------------------------------ */

static SF_NOINLINE void sf_add_impl(const struct wind_sf_format *fmt,
                                    const uint64_t a[2], const uint64_t b[2],
                                    uint64_t out[2])
{
    struct sf_parts pa, pb;
    unpack(fmt, a, &pa);
    unpack(fmt, b, &pb);
    if (pa.cls == SF_NAN || pb.cls == SF_NAN) {
        make_nan_from_parts(fmt, &pa, &pb, out);
        return;
    }
    if (pa.cls == SF_INF || pb.cls == SF_INF) {
        if (pa.cls == SF_INF && pb.cls == SF_INF && pa.sign != pb.sign) {
            pack_nan_canonical(fmt, 0, out);
            return;
        }
        int sign = pa.cls == SF_INF ? pa.sign : pb.sign;
        pack_inf(fmt, sign, out);
        return;
    }
    if (pa.cls == SF_ZERO && pb.cls == SF_ZERO) {
        int sign = pa.sign == pb.sign ? pa.sign : 0;
        pack_zero(fmt, sign, out);
        return;
    }
    if (pa.cls == SF_ZERO) {
        out[0] = b[0];
        out[1] = b[1];
        return;
    }
    if (pb.cls == SF_ZERO) {
        out[0] = a[0];
        out[1] = a[1];
        return;
    }
    int e_max = pa.e > pb.e ? pa.e : pb.e;
    u256 wa, wb;
    u256_from_u128(&wa, &pa.sig);
    u256_shl(&wa, &wa, 3);
    u256_from_u128(&wb, &pb.sig);
    u256_shl(&wb, &wb, 3);
    if (pa.e < e_max) {
        unsigned r = (unsigned)(e_max - pa.e);
        u256 q;
        u256_zero(&q);
        if (r < 256) {
            u256_shr(&q, &wa, r);
            if (u256_bits_below(&wa, r))
                q.w[0] |= 1;
        }
        u256_copy(&wa, &q);
    } else if (pb.e < e_max) {
        unsigned r = (unsigned)(e_max - pb.e);
        u256 q;
        u256_zero(&q);
        if (r < 256) {
            u256_shr(&q, &wb, r);
            if (u256_bits_below(&wb, r))
                q.w[0] |= 1;
        }
        u256_copy(&wb, &q);
    }
    int sign;
    u256 res;
    if (pa.sign == pb.sign) {
        u256_add(&res, &wa, &wb);
        sign = pa.sign;
    } else {
        int cmp = u256_ge(&wa, &wb) ? (u256_ge(&wb, &wa) ? 0 : 1) : -1;
        if (cmp == 0) {
            pack_zero(fmt, 0, out);
            return;
        }
        if (cmp > 0) {
            u256_sub(&res, &wa, &wb);
            sign = pa.sign;
        } else {
            u256_sub(&res, &wb, &wa);
            sign = pb.sign;
        }
    }
    pack_round(fmt, sign, &res, e_max - 3, out);
}

void wind_sf_add(const struct wind_sf_format *fmt,
                 const uint64_t a[2], const uint64_t b[2], uint64_t out[2])
{
    sf_add_impl(fmt, a, b, out);
}

void wind_sf_sub(const struct wind_sf_format *fmt,
                 const uint64_t a[2], const uint64_t b[2], uint64_t out[2])
{
    uint64_t nb[2] = { b[0], b[1] };
    unsigned sign_pos = (unsigned)(fmt->total_bits - 1);
    if (sign_pos < 64)
        nb[0] ^= (uint64_t)1 << sign_pos;
    else
        nb[1] ^= (uint64_t)1 << (sign_pos - 64);
    sf_add_impl(fmt, a, nb, out);
}

void wind_sf_mul(const struct wind_sf_format *fmt,
                 const uint64_t a[2], const uint64_t b[2], uint64_t out[2])
{
    struct sf_parts pa, pb;
    unpack(fmt, a, &pa);
    unpack(fmt, b, &pb);
    if (pa.cls == SF_NAN || pb.cls == SF_NAN) {
        make_nan_from_parts(fmt, &pa, &pb, out);
        return;
    }
    int sign = pa.sign ^ pb.sign;
    if ((pa.cls == SF_INF && pb.cls == SF_ZERO)
        || (pb.cls == SF_INF && pa.cls == SF_ZERO)) {
        pack_nan_canonical(fmt, 0, out);
        return;
    }
    if (pa.cls == SF_INF || pb.cls == SF_INF) {
        pack_inf(fmt, sign, out);
        return;
    }
    if (pa.cls == SF_ZERO || pb.cls == SF_ZERO) {
        pack_zero(fmt, sign, out);
        return;
    }
    u256 prod;
    u128_mul_to_u256(&prod, &pa.sig, &pb.sig);
    pack_round(fmt, sign, &prod, pa.e + pb.e, out);
}

static SF_NOINLINE void u128_div_wide(const u256 *dividend,
                                      const u128 *divisor, u128 *quotient)
{
    int top = u256_bitlen(dividend) - 1;
    u128 rem;
    u128_zero(&rem);
    u128_zero(quotient);
    for (int i = top; i >= 0; --i) {
        uint64_t bit = (uint64_t)u256_bit(dividend, i);
        rem.hi = (rem.hi << 1) | (rem.lo >> 63);
        rem.lo = (rem.lo << 1) | bit;
        quotient->hi = (quotient->hi << 1) | (quotient->lo >> 63);
        quotient->lo <<= 1;
        if (u128_ge(&rem, divisor)) {
            u128 d;
            u128_sub(&d, &rem, divisor);
            u128_copy(&rem, &d);
            quotient->lo |= 1;
        }
    }
}

void wind_sf_div(const struct wind_sf_format *fmt,
                 const uint64_t a[2], const uint64_t b[2], uint64_t out[2])
{
    struct sf_parts pa, pb;
    unpack(fmt, a, &pa);
    unpack(fmt, b, &pb);
    if (pa.cls == SF_NAN || pb.cls == SF_NAN) {
        make_nan_from_parts(fmt, &pa, &pb, out);
        return;
    }
    int sign = pa.sign ^ pb.sign;
    if ((pa.cls == SF_INF && pb.cls == SF_INF)
        || (pa.cls == SF_ZERO && pb.cls == SF_ZERO)) {
        pack_nan_canonical(fmt, 0, out);
        return;
    }
    if (pa.cls == SF_INF || pb.cls == SF_ZERO) {
        pack_inf(fmt, sign, out);
        return;
    }
    if (pb.cls == SF_INF || pa.cls == SF_ZERO) {
        pack_zero(fmt, sign, out);
        return;
    }
    const int K = 124;
    u256 dividend;
    u256_from_u128(&dividend, &pa.sig);
    u256_shl(&dividend, &dividend, K);
    u128 q;
    u128_div_wide(&dividend, &pb.sig, &q);
    u256 q256;
    u256_from_u128(&q256, &q);
    pack_round(fmt, sign, &q256, pa.e - pb.e - K, out);
}

void wind_sf_neg(const struct wind_sf_format *fmt,
                 const uint64_t a[2], uint64_t out[2])
{
    out[0] = a[0];
    out[1] = a[1];
    unsigned sign_pos = (unsigned)(fmt->total_bits - 1);
    if (sign_pos < 64)
        out[0] ^= (uint64_t)1 << sign_pos;
    else
        out[1] ^= (uint64_t)1 << (sign_pos - 64);
}

/* ------------------------------------------------------------------ */
/* Comparisons                                                         */
/* ------------------------------------------------------------------ */

int wind_sf_cmp(const struct wind_sf_format *fmt,
                const uint64_t a[2], const uint64_t b[2])
{
    struct sf_parts pa, pb;
    unpack(fmt, a, &pa);
    unpack(fmt, b, &pb);
    if (pa.cls == SF_NAN || pb.cls == SF_NAN)
        return -2;
    if (pa.cls == SF_ZERO && pb.cls == SF_ZERO)
        return 0;
    if (pa.cls == SF_ZERO)
        return pb.sign ? 1 : -1;
    if (pb.cls == SF_ZERO)
        return pa.sign ? -1 : 1;
    if (pa.cls == SF_INF || pb.cls == SF_INF) {
        if (pa.cls == SF_INF && pb.cls == SF_INF) {
            if (pa.sign == pb.sign)
                return 0;
            return pa.sign ? -1 : 1;
        }
        if (pa.cls == SF_INF)
            return pa.sign ? -1 : 1;
        return pb.sign ? 1 : -1;
    }
    if (pa.sign != pb.sign)
        return pa.sign ? -1 : 1;
    int mag;
    if (pa.e != pb.e)
        mag = pa.e < pb.e ? -1 : 1;
    else
        mag = u128_cmp(&pa.sig, &pb.sig);
    if (pa.sign)
        mag = -mag;
    return mag;
}

int wind_sf_unordered(const struct wind_sf_format *fmt,
                      const uint64_t a[2], const uint64_t b[2])
{
    struct sf_parts pa, pb;
    unpack(fmt, a, &pa);
    unpack(fmt, b, &pb);
    return pa.cls == SF_NAN || pb.cls == SF_NAN;
}

/* ------------------------------------------------------------------ */
/* Conversions                                                         */
/* ------------------------------------------------------------------ */

void wind_sf_from_i64(const struct wind_sf_format *fmt, uint64_t value,
                      int is_signed, uint64_t out[2])
{
    int sign = 0;
    uint64_t mag = value;
    if (is_signed && (int64_t)value < 0) {
        sign = 1;
        mag = (uint64_t)0 - value;
    }
    if (mag == 0) {
        pack_zero(fmt, sign, out);
        return;
    }
    u256 sig;
    u256_from_u64(&sig, mag);
    pack_round(fmt, sign, &sig, 0, out);
}

uint64_t wind_sf_to_i64(const struct wind_sf_format *fmt, const uint64_t in[2],
                        int is_signed)
{
    struct sf_parts p;
    unpack(fmt, in, &p);
    if (p.cls == SF_ZERO || p.cls == SF_NAN)
        return 0;
    if (p.cls == SF_INF)
        return is_signed ? (p.sign ? (uint64_t)1 << 63 : 0x7fffffffffffffffULL)
                         : (p.sign ? 0 : 0xffffffffffffffffULL);
    u128 mag;
    if (p.e >= 0) {
        if (p.e >= 64 || u128_bitlen(&p.sig) + p.e > 64)
            return is_signed ? (p.sign ? (uint64_t)1 << 63 : 0x7fffffffffffffffULL)
                             : (p.sign ? 0 : 0xffffffffffffffffULL);
        u128_shl(&mag, &p.sig, (unsigned)p.e);
    } else {
        unsigned r = (unsigned)(-p.e);
        u128_shr(&mag, &p.sig, r);
    }
    if (mag.hi != 0) {
        if (is_signed)
            return p.sign ? (uint64_t)1 << 63 : 0x7fffffffffffffffULL;
        return p.sign ? 0 : 0xffffffffffffffffULL;
    }
    uint64_t m = mag.lo;
    if (is_signed) {
        if (p.sign) {
            if (m >= ((uint64_t)1 << 63))
                return (uint64_t)1 << 63;
            return (uint64_t)0 - m;
        }
        if (m > 0x7fffffffffffffffULL)
            return 0x7fffffffffffffffULL;
        return m;
    }
    if (p.sign)
        return 0;
    return m;
}

void wind_sf_convert(const struct wind_sf_format *dst_fmt,
                     const struct wind_sf_format *src_fmt,
                     const uint64_t in[2], uint64_t out[2])
{
    struct sf_parts p;
    unpack(src_fmt, in, &p);
    if (p.cls == SF_ZERO) {
        pack_zero(dst_fmt, p.sign, out);
        return;
    }
    if (p.cls == SF_INF) {
        pack_inf(dst_fmt, p.sign, out);
        return;
    }
    if (p.cls == SF_NAN) {
        u128 frac;
        u128_zero(&frac);
        int src_m = src_fmt->mant_bits - 1;
        int dst_m = dst_fmt->mant_bits - 1;
        if (dst_m >= src_m)
            u128_shl(&frac, &p.sig, (unsigned)(dst_m - src_m));
        else
            u128_shr(&frac, &p.sig, (unsigned)(src_m - dst_m));
        pack_nan(dst_fmt, p.sign, &frac, out);
        return;
    }
    u256 sig;
    u256_from_u128(&sig, &p.sig);
    pack_round(dst_fmt, p.sign, &sig, p.e, out);
}

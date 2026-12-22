/*
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Compiler runtime soft-float entry points for RISC-Wind.
 *
 * Floating-point values travel in integer registers: f32/f64 use the low
 * 32/64 bits of one register, while fp128 follows the backend's hidden
 * return-pointer / two-register convention via the long double type.
 */

#include "softfloat_private.h"

#include <string.h>
#include <stdint.h>

static void ld_to_bits(long double x, uint64_t out[2])
{
    memcpy(out, &x, 16);
}

static long double bits_to_ld(const uint64_t in[2])
{
    long double r;
    memcpy(&r, in, 16);
    return r;
}

/* ------------------------------------------------------------------ */
/* f32                                                                 */
/* ------------------------------------------------------------------ */

uint32_t __addsf3(uint32_t a, uint32_t b)
{
    uint64_t ab[2] = { a, 0 }, bb[2] = { b, 0 }, r[2];
    wind_sf_add(&wind_sf_f32, ab, bb, r);
    return (uint32_t)r[0];
}

uint32_t __subsf3(uint32_t a, uint32_t b)
{
    uint64_t ab[2] = { a, 0 }, bb[2] = { b, 0 }, r[2];
    wind_sf_sub(&wind_sf_f32, ab, bb, r);
    return (uint32_t)r[0];
}

uint32_t __mulsf3(uint32_t a, uint32_t b)
{
    uint64_t ab[2] = { a, 0 }, bb[2] = { b, 0 }, r[2];
    wind_sf_mul(&wind_sf_f32, ab, bb, r);
    return (uint32_t)r[0];
}

uint32_t __divsf3(uint32_t a, uint32_t b)
{
    uint64_t ab[2] = { a, 0 }, bb[2] = { b, 0 }, r[2];
    wind_sf_div(&wind_sf_f32, ab, bb, r);
    return (uint32_t)r[0];
}

uint32_t __negsf2(uint32_t a)
{
    uint64_t ab[2] = { a, 0 }, r[2];
    wind_sf_neg(&wind_sf_f32, ab, r);
    return (uint32_t)r[0];
}

static int sf32_cmp(uint32_t a, uint32_t b)
{
    uint64_t ab[2] = { a, 0 }, bb[2] = { b, 0 };
    return wind_sf_cmp(&wind_sf_f32, ab, bb);
}

int32_t __eqsf2(uint32_t a, uint32_t b)
{
    return sf32_cmp(a, b) == 0 ? 0 : 1;
}

int32_t __nesf2(uint32_t a, uint32_t b)
{
    return sf32_cmp(a, b) == 0 ? 0 : 1;
}

int32_t __ltsf2(uint32_t a, uint32_t b)
{
    int c = sf32_cmp(a, b);
    return c == -2 ? 1 : c;
}

int32_t __lesf2(uint32_t a, uint32_t b)
{
    int c = sf32_cmp(a, b);
    return c == -2 ? 1 : c;
}

int32_t __gtsf2(uint32_t a, uint32_t b)
{
    int c = sf32_cmp(a, b);
    return c == -2 ? -1 : c;
}

int32_t __gesf2(uint32_t a, uint32_t b)
{
    int c = sf32_cmp(a, b);
    return c == -2 ? -1 : c;
}

int32_t __unordsf2(uint32_t a, uint32_t b)
{
    uint64_t ab[2] = { a, 0 }, bb[2] = { b, 0 };
    return wind_sf_unordered(&wind_sf_f32, ab, bb);
}

/* ------------------------------------------------------------------ */
/* f64                                                                 */
/* ------------------------------------------------------------------ */

uint64_t __adddf3(uint64_t a, uint64_t b)
{
    uint64_t ab[2] = { a, 0 }, bb[2] = { b, 0 }, r[2];
    wind_sf_add(&wind_sf_f64, ab, bb, r);
    return r[0];
}

uint64_t __subdf3(uint64_t a, uint64_t b)
{
    uint64_t ab[2] = { a, 0 }, bb[2] = { b, 0 }, r[2];
    wind_sf_sub(&wind_sf_f64, ab, bb, r);
    return r[0];
}

uint64_t __muldf3(uint64_t a, uint64_t b)
{
    uint64_t ab[2] = { a, 0 }, bb[2] = { b, 0 }, r[2];
    wind_sf_mul(&wind_sf_f64, ab, bb, r);
    return r[0];
}

uint64_t __divdf3(uint64_t a, uint64_t b)
{
    uint64_t ab[2] = { a, 0 }, bb[2] = { b, 0 }, r[2];
    wind_sf_div(&wind_sf_f64, ab, bb, r);
    return r[0];
}

uint64_t __negdf2(uint64_t a)
{
    uint64_t ab[2] = { a, 0 }, r[2];
    wind_sf_neg(&wind_sf_f64, ab, r);
    return r[0];
}

static int sf64_cmp(uint64_t a, uint64_t b)
{
    uint64_t ab[2] = { a, 0 }, bb[2] = { b, 0 };
    return wind_sf_cmp(&wind_sf_f64, ab, bb);
}

int32_t __eqdf2(uint64_t a, uint64_t b)
{
    return sf64_cmp(a, b) == 0 ? 0 : 1;
}

int32_t __nedf2(uint64_t a, uint64_t b)
{
    return sf64_cmp(a, b) == 0 ? 0 : 1;
}

int32_t __ltdf2(uint64_t a, uint64_t b)
{
    int c = sf64_cmp(a, b);
    return c == -2 ? 1 : c;
}

int32_t __ledf2(uint64_t a, uint64_t b)
{
    int c = sf64_cmp(a, b);
    return c == -2 ? 1 : c;
}

int32_t __gtdf2(uint64_t a, uint64_t b)
{
    int c = sf64_cmp(a, b);
    return c == -2 ? -1 : c;
}

int32_t __gedf2(uint64_t a, uint64_t b)
{
    int c = sf64_cmp(a, b);
    return c == -2 ? -1 : c;
}

int32_t __unorddf2(uint64_t a, uint64_t b)
{
    uint64_t ab[2] = { a, 0 }, bb[2] = { b, 0 };
    return wind_sf_unordered(&wind_sf_f64, ab, bb);
}

/* ------------------------------------------------------------------ */
/* fp128 / long double                                                 */
/* ------------------------------------------------------------------ */

long double __addtf3(long double a, long double b)
{
    uint64_t ab[2], bb[2], r[2];
    ld_to_bits(a, ab);
    ld_to_bits(b, bb);
    wind_sf_add(&wind_sf_f128, ab, bb, r);
    return bits_to_ld(r);
}

long double __subtf3(long double a, long double b)
{
    uint64_t ab[2], bb[2], r[2];
    ld_to_bits(a, ab);
    ld_to_bits(b, bb);
    wind_sf_sub(&wind_sf_f128, ab, bb, r);
    return bits_to_ld(r);
}

long double __multf3(long double a, long double b)
{
    uint64_t ab[2], bb[2], r[2];
    ld_to_bits(a, ab);
    ld_to_bits(b, bb);
    wind_sf_mul(&wind_sf_f128, ab, bb, r);
    return bits_to_ld(r);
}

long double __divtf3(long double a, long double b)
{
    uint64_t ab[2], bb[2], r[2];
    ld_to_bits(a, ab);
    ld_to_bits(b, bb);
    wind_sf_div(&wind_sf_f128, ab, bb, r);
    return bits_to_ld(r);
}

long double __negtf2(long double a)
{
    uint64_t ab[2], r[2];
    ld_to_bits(a, ab);
    wind_sf_neg(&wind_sf_f128, ab, r);
    return bits_to_ld(r);
}

static int sftf_cmp(long double a, long double b)
{
    uint64_t ab[2], bb[2];
    ld_to_bits(a, ab);
    ld_to_bits(b, bb);
    return wind_sf_cmp(&wind_sf_f128, ab, bb);
}

int32_t __eqtf2(long double a, long double b)
{
    return sftf_cmp(a, b) == 0 ? 0 : 1;
}

int32_t __netf2(long double a, long double b)
{
    return sftf_cmp(a, b) == 0 ? 0 : 1;
}

int32_t __lttf2(long double a, long double b)
{
    int c = sftf_cmp(a, b);
    return c == -2 ? 1 : c;
}

int32_t __letf2(long double a, long double b)
{
    int c = sftf_cmp(a, b);
    return c == -2 ? 1 : c;
}

int32_t __gttf2(long double a, long double b)
{
    int c = sftf_cmp(a, b);
    return c == -2 ? -1 : c;
}

int32_t __getf2(long double a, long double b)
{
    int c = sftf_cmp(a, b);
    return c == -2 ? -1 : c;
}

int32_t __unordtf2(long double a, long double b)
{
    uint64_t ab[2], bb[2];
    ld_to_bits(a, ab);
    ld_to_bits(b, bb);
    return wind_sf_unordered(&wind_sf_f128, ab, bb);
}

/* ------------------------------------------------------------------ */
/* Conversions                                                         */
/* ------------------------------------------------------------------ */

uint64_t __extendsfdf2(uint32_t a)
{
    uint64_t ab[2] = { a, 0 }, r[2];
    wind_sf_convert(&wind_sf_f64, &wind_sf_f32, ab, r);
    return r[0];
}

uint32_t __truncdfsf2(uint64_t a)
{
    uint64_t ab[2] = { a, 0 }, r[2];
    wind_sf_convert(&wind_sf_f32, &wind_sf_f64, ab, r);
    return (uint32_t)r[0];
}

long double __extendsftf2(uint32_t a)
{
    uint64_t ab[2] = { a, 0 }, r[2];
    wind_sf_convert(&wind_sf_f128, &wind_sf_f32, ab, r);
    return bits_to_ld(r);
}

long double __extenddftf2(uint64_t a)
{
    uint64_t ab[2] = { a, 0 }, r[2];
    wind_sf_convert(&wind_sf_f128, &wind_sf_f64, ab, r);
    return bits_to_ld(r);
}

uint64_t __trunctfdf2(long double a)
{
    uint64_t ab[2], r[2];
    ld_to_bits(a, ab);
    wind_sf_convert(&wind_sf_f64, &wind_sf_f128, ab, r);
    return r[0];
}

uint32_t __trunctfsf2(long double a)
{
    uint64_t ab[2], r[2];
    ld_to_bits(a, ab);
    wind_sf_convert(&wind_sf_f32, &wind_sf_f128, ab, r);
    return (uint32_t)r[0];
}

/* f32 */
uint32_t __floatsisf(int32_t x)
{
    uint64_t out[2];
    wind_sf_from_i64(&wind_sf_f32, (uint64_t)(int64_t)x, 1, out);
    return (uint32_t)out[0];
}

uint32_t __floatunsisf(uint32_t x)
{
    uint64_t out[2];
    wind_sf_from_i64(&wind_sf_f32, (uint64_t)x, 0, out);
    return (uint32_t)out[0];
}

uint32_t __floatdisf(int64_t x)
{
    uint64_t out[2];
    wind_sf_from_i64(&wind_sf_f32, (uint64_t)x, 1, out);
    return (uint32_t)out[0];
}

uint32_t __floatundisf(uint64_t x)
{
    uint64_t out[2];
    wind_sf_from_i64(&wind_sf_f32, x, 0, out);
    return (uint32_t)out[0];
}

/* f64 */
uint64_t __floatsidf(int32_t x)
{
    uint64_t out[2];
    wind_sf_from_i64(&wind_sf_f64, (uint64_t)(int64_t)x, 1, out);
    return out[0];
}

uint64_t __floatunsidf(uint32_t x)
{
    uint64_t out[2];
    wind_sf_from_i64(&wind_sf_f64, (uint64_t)x, 0, out);
    return out[0];
}

uint64_t __floatdidf(int64_t x)
{
    uint64_t out[2];
    wind_sf_from_i64(&wind_sf_f64, (uint64_t)x, 1, out);
    return out[0];
}

uint64_t __floatundidf(uint64_t x)
{
    uint64_t out[2];
    wind_sf_from_i64(&wind_sf_f64, x, 0, out);
    return out[0];
}

/* fp128 */
long double __floatsitf(int32_t x)
{
    uint64_t out[2];
    wind_sf_from_i64(&wind_sf_f128, (uint64_t)(int64_t)x, 1, out);
    return bits_to_ld(out);
}

long double __floatunsitf(uint32_t x)
{
    uint64_t out[2];
    wind_sf_from_i64(&wind_sf_f128, (uint64_t)x, 0, out);
    return bits_to_ld(out);
}

long double __floatditf(int64_t x)
{
    uint64_t out[2];
    wind_sf_from_i64(&wind_sf_f128, (uint64_t)x, 1, out);
    return bits_to_ld(out);
}

long double __floatunditf(uint64_t x)
{
    uint64_t out[2];
    wind_sf_from_i64(&wind_sf_f128, x, 0, out);
    return bits_to_ld(out);
}

/* to int */
int32_t __fixsfsi(uint32_t a)
{
    uint64_t ab[2] = { a, 0 };
    return (int32_t)wind_sf_to_i64(&wind_sf_f32, ab, 1);
}

uint32_t __fixunssfsi(uint32_t a)
{
    uint64_t ab[2] = { a, 0 };
    return (uint32_t)wind_sf_to_i64(&wind_sf_f32, ab, 0);
}

int64_t __fixsfdi(uint32_t a)
{
    uint64_t ab[2] = { a, 0 };
    return (int64_t)wind_sf_to_i64(&wind_sf_f32, ab, 1);
}

uint64_t __fixunssfdi(uint32_t a)
{
    uint64_t ab[2] = { a, 0 };
    return wind_sf_to_i64(&wind_sf_f32, ab, 0);
}

int32_t __fixdfsi(uint64_t a)
{
    uint64_t ab[2] = { a, 0 };
    return (int32_t)wind_sf_to_i64(&wind_sf_f64, ab, 1);
}

uint32_t __fixunsdfsi(uint64_t a)
{
    uint64_t ab[2] = { a, 0 };
    return (uint32_t)wind_sf_to_i64(&wind_sf_f64, ab, 0);
}

int64_t __fixdfdi(uint64_t a)
{
    uint64_t ab[2] = { a, 0 };
    return (int64_t)wind_sf_to_i64(&wind_sf_f64, ab, 1);
}

uint64_t __fixunsdfdi(uint64_t a)
{
    uint64_t ab[2] = { a, 0 };
    return wind_sf_to_i64(&wind_sf_f64, ab, 0);
}

int32_t __fixtfsi(long double a)
{
    uint64_t ab[2];
    ld_to_bits(a, ab);
    return (int32_t)wind_sf_to_i64(&wind_sf_f128, ab, 1);
}

uint32_t __fixunstfsi(long double a)
{
    uint64_t ab[2];
    ld_to_bits(a, ab);
    return (uint32_t)wind_sf_to_i64(&wind_sf_f128, ab, 0);
}

int64_t __fixtfdi(long double a)
{
    uint64_t ab[2];
    ld_to_bits(a, ab);
    return (int64_t)wind_sf_to_i64(&wind_sf_f128, ab, 1);
}

uint64_t __fixunstfdi(long double a)
{
    uint64_t ab[2];
    ld_to_bits(a, ab);
    return wind_sf_to_i64(&wind_sf_f128, ab, 0);
}

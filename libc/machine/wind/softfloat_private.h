/*
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Internal interface for the RISC-Wind soft-float runtime.
 */

#ifndef WIND_SOFTFLOAT_PRIVATE_H
#define WIND_SOFTFLOAT_PRIVATE_H

#include <stdint.h>

struct wind_sf_format {
    int total_bits;
    int exp_bits;
    int mant_bits; /* includes the implicit leading bit */
    int bias;
    int emin;
    int emax;
};

extern const struct wind_sf_format wind_sf_f32;
extern const struct wind_sf_format wind_sf_f64;
extern const struct wind_sf_format wind_sf_f128;

void wind_sf_add(const struct wind_sf_format *fmt,
                 const uint64_t a[2], const uint64_t b[2], uint64_t out[2]);
void wind_sf_sub(const struct wind_sf_format *fmt,
                 const uint64_t a[2], const uint64_t b[2], uint64_t out[2]);
void wind_sf_mul(const struct wind_sf_format *fmt,
                 const uint64_t a[2], const uint64_t b[2], uint64_t out[2]);
void wind_sf_div(const struct wind_sf_format *fmt,
                 const uint64_t a[2], const uint64_t b[2], uint64_t out[2]);
void wind_sf_neg(const struct wind_sf_format *fmt,
                 const uint64_t a[2], uint64_t out[2]);
/* Returns -2 if unordered, otherwise -1, 0, 1 as a ? b. */
int wind_sf_cmp(const struct wind_sf_format *fmt,
                const uint64_t a[2], const uint64_t b[2]);
int wind_sf_unordered(const struct wind_sf_format *fmt,
                      const uint64_t a[2], const uint64_t b[2]);
void wind_sf_from_i64(const struct wind_sf_format *fmt, uint64_t value,
                      int is_signed, uint64_t out[2]);
uint64_t wind_sf_to_i64(const struct wind_sf_format *fmt, const uint64_t in[2],
                        int is_signed);
void wind_sf_convert(const struct wind_sf_format *dst_fmt,
                     const struct wind_sf_format *src_fmt,
                     const uint64_t in[2], uint64_t out[2]);

/* Compiler runtime entry points (binary32, binary64, binary128). */
uint32_t __addsf3(uint32_t a, uint32_t b);
uint32_t __subsf3(uint32_t a, uint32_t b);
uint32_t __mulsf3(uint32_t a, uint32_t b);
uint32_t __divsf3(uint32_t a, uint32_t b);
uint32_t __negsf2(uint32_t a);
int32_t __eqsf2(uint32_t a, uint32_t b);
int32_t __nesf2(uint32_t a, uint32_t b);
int32_t __ltsf2(uint32_t a, uint32_t b);
int32_t __lesf2(uint32_t a, uint32_t b);
int32_t __gtsf2(uint32_t a, uint32_t b);
int32_t __gesf2(uint32_t a, uint32_t b);
int32_t __unordsf2(uint32_t a, uint32_t b);
uint64_t __adddf3(uint64_t a, uint64_t b);
uint64_t __subdf3(uint64_t a, uint64_t b);
uint64_t __muldf3(uint64_t a, uint64_t b);
uint64_t __divdf3(uint64_t a, uint64_t b);
uint64_t __negdf2(uint64_t a);
int32_t __eqdf2(uint64_t a, uint64_t b);
int32_t __nedf2(uint64_t a, uint64_t b);
int32_t __ltdf2(uint64_t a, uint64_t b);
int32_t __ledf2(uint64_t a, uint64_t b);
int32_t __gtdf2(uint64_t a, uint64_t b);
int32_t __gedf2(uint64_t a, uint64_t b);
int32_t __unorddf2(uint64_t a, uint64_t b);
long double __addtf3(long double a, long double b);
long double __subtf3(long double a, long double b);
long double __multf3(long double a, long double b);
long double __divtf3(long double a, long double b);
long double __negtf2(long double a);
int32_t __eqtf2(long double a, long double b);
int32_t __netf2(long double a, long double b);
int32_t __lttf2(long double a, long double b);
int32_t __letf2(long double a, long double b);
int32_t __gttf2(long double a, long double b);
int32_t __getf2(long double a, long double b);
int32_t __unordtf2(long double a, long double b);
uint64_t __extendsfdf2(uint32_t a);
uint32_t __truncdfsf2(uint64_t a);
long double __extendsftf2(uint32_t a);
long double __extenddftf2(uint64_t a);
uint64_t __trunctfdf2(long double a);
uint32_t __trunctfsf2(long double a);
uint32_t __floatsisf(int32_t x);
uint32_t __floatunsisf(uint32_t x);
uint32_t __floatdisf(int64_t x);
uint32_t __floatundisf(uint64_t x);
uint64_t __floatsidf(int32_t x);
uint64_t __floatunsidf(uint32_t x);
uint64_t __floatdidf(int64_t x);
uint64_t __floatundidf(uint64_t x);
long double __floatsitf(int32_t x);
long double __floatunsitf(uint32_t x);
long double __floatditf(int64_t x);
long double __floatunditf(uint64_t x);
int32_t __fixsfsi(uint32_t a);
uint32_t __fixunssfsi(uint32_t a);
int64_t __fixsfdi(uint32_t a);
uint64_t __fixunssfdi(uint32_t a);
int32_t __fixdfsi(uint64_t a);
uint32_t __fixunsdfsi(uint64_t a);
int64_t __fixdfdi(uint64_t a);
uint64_t __fixunsdfdi(uint64_t a);
int32_t __fixtfsi(long double a);
uint32_t __fixunstfsi(long double a);
int64_t __fixtfdi(long double a);
uint64_t __fixunstfdi(long double a);

#endif

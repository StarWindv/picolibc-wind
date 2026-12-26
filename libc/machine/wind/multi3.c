/*
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * __multi3 runtime helper for the Wind C ABI.
 *
 * Clang lowers 128-bit multiplication (for example the overflow checks
 * generated from picolibc's mul_overflow) to __multi3.  The Wind LLVM backend
 * does not support i128 operations directly, so the hidden result pointer
 * arrives in NR1 and the two 128-bit operands arrive as (low, high) pairs in
 * NR2..NR5.  A plain C function with this parameter list matches that ABI.
 */

typedef unsigned long wind_u64;

void __multi3(wind_u64 *out, wind_u64 alo, wind_u64 ahi, wind_u64 blo, wind_u64 bhi);

void
__multi3(wind_u64 *out, wind_u64 alo, wind_u64 ahi, wind_u64 blo, wind_u64 bhi)
{
    const wind_u64 mask = 0xFFFFFFFFUL;
    wind_u64 a0 = alo & mask;
    wind_u64 a1 = alo >> 32;
    wind_u64 b0 = blo & mask;
    wind_u64 b1 = blo >> 32;

    wind_u64 p00 = a0 * b0;
    wind_u64 p01 = a0 * b1;
    wind_u64 p10 = a1 * b0;
    wind_u64 p11 = a1 * b1;

    wind_u64 mid = (p00 >> 32) + (p01 & mask) + (p10 & mask);
    wind_u64 lo = (p00 & mask) | (mid << 32);
    wind_u64 hi = p11 + (p01 >> 32) + (p10 >> 32) + (mid >> 32);

    hi += alo * bhi + ahi * blo;
    out[0] = lo;
    out[1] = hi;
}

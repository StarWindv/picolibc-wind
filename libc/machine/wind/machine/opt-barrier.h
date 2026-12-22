/*
 * Wind optimization barriers.
 *
 * Wind does not have an inline assembler backend, so use the portable
 * volatile-variable barriers instead of empty inline-asm statements.
 */

#ifndef _MACHINE_OPT_BARRIER_H_
#define _MACHINE_OPT_BARRIER_H_

#define __WIND_OPT_BARRIER_FN(name, type)          \
    static __always_inline type name(type __x)     \
    {                                              \
        volatile type __v = __x;                   \
        return __v;                                \
    }

__WIND_OPT_BARRIER_FN(__wind_barrier_float_f, float)
__WIND_OPT_BARRIER_FN(__wind_barrier_float_d, double)
__WIND_OPT_BARRIER_FN(__wind_barrier_float_l, long double)
__WIND_OPT_BARRIER_FN(__wind_barrier_int_i, int)
__WIND_OPT_BARRIER_FN(__wind_barrier_int_ui, unsigned int)
__WIND_OPT_BARRIER_FN(__wind_barrier_int_l, long)
__WIND_OPT_BARRIER_FN(__wind_barrier_int_ul, unsigned long)
__WIND_OPT_BARRIER_FN(__wind_barrier_int_ll, long long)
__WIND_OPT_BARRIER_FN(__wind_barrier_int_ull, unsigned long long)

#undef __WIND_OPT_BARRIER_FN

#define __barrier_float_f __wind_barrier_float_f
#define __barrier_float_d __wind_barrier_float_d
#define __barrier_float_l __wind_barrier_float_l
#define __barrier_int_i __wind_barrier_int_i
#define __barrier_int_ui __wind_barrier_int_ui
#define __barrier_int_l __wind_barrier_int_l
#define __barrier_int_ul __wind_barrier_int_ul
#define __barrier_int_ll __wind_barrier_int_ll
#define __barrier_int_ull __wind_barrier_int_ull

#endif /* _MACHINE_OPT_BARRIER_H_ */

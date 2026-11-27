
/*
 * Copyright (C) Nginx, Inc.
 *
 * Checked integer arithmetic using ISO C types.  Techniques adapted from
 * Armadillo (Apache-2.0), OpenBLAS (BSD-3-Clause), and LAPACK
 * (BSD-3-Clause); this implementation has no external library dependency.
 */


#ifndef NGX_MATH_H_INCLUDED
#define NGX_MATH_H_INCLUDED


#include <stddef.h>
#include <stdint.h>


/* Reserve the signed-size boundary as an unallocatable overflow sentinel. */

#define NGX_MATH_SIZE_SENTINEL  (SIZE_MAX >> 1)


static inline int
ngx_priv_math_valid_size(size_t size)
{
    return size < NGX_MATH_SIZE_SENTINEL ? 0 : -1;
}


static inline int
ngx_priv_math_add_size(size_t a, size_t b, size_t *result)
{
    size_t  max = NGX_MATH_SIZE_SENTINEL - 1;

    if (a > max || b > max - a) {
        *result = NGX_MATH_SIZE_SENTINEL;
        return -1;
    }

    *result = a + b;
    return 0;
}


static inline int
ngx_priv_math_mul_size(size_t a, size_t b, size_t *result)
{
#if defined(__clang__) || (defined(__GNUC__) && (__GNUC__ >= 5))
    size_t  value;

    if (__builtin_mul_overflow(a, b, &value)
        || value >= NGX_MATH_SIZE_SENTINEL)
    {
        *result = NGX_MATH_SIZE_SENTINEL;
        return -1;
    }

    *result = value;
    return 0;
#else
    size_t  max = NGX_MATH_SIZE_SENTINEL - 1;

    if (a == 0 || b == 0) {
        *result = 0;
        return 0;
    }

    if (a > max || b > max / a) {
        *result = NGX_MATH_SIZE_SENTINEL;
        return -1;
    }

    *result = a * b;
    return 0;
#endif
}


static inline int
ngx_priv_math_add_uint(uintptr_t a, uintptr_t b, uintptr_t *result)
{
    uintptr_t  max = (uintptr_t) NGX_MATH_SIZE_SENTINEL - 1;

    if (a > max || b > max - a) {
        *result = (uintptr_t) NGX_MATH_SIZE_SENTINEL;
        return -1;
    }

    *result = a + b;
    return 0;
}


static inline size_t
ngx_priv_math_sat_add_size(size_t a, size_t b)
{
    size_t  result;

    if (ngx_priv_math_add_size(a, b, &result) != 0) {
        return NGX_MATH_SIZE_SENTINEL;
    }

    return result;
}


static inline size_t
ngx_priv_math_sat_mul_size(size_t a, size_t b)
{
    size_t  result;

    if (ngx_priv_math_mul_size(a, b, &result) != 0) {
        return NGX_MATH_SIZE_SENTINEL;
    }

    return result;
}


static inline size_t
ngx_priv_math_acc2_size(size_t total, size_t a, size_t b)
{
    return ngx_priv_math_sat_add_size(ngx_priv_math_sat_add_size(total, a), b);
}


static inline size_t
ngx_priv_math_acc3_size(size_t total, size_t a, size_t b, size_t c)
{
    return ngx_priv_math_sat_add_size(ngx_priv_math_acc2_size(total, a, b), c);
}


static inline size_t
ngx_priv_math_acc4_size(size_t total, size_t a, size_t b, size_t c, size_t d)
{
    return ngx_priv_math_sat_add_size(ngx_priv_math_acc3_size(total, a, b, c),
                                      d);
}


static inline size_t
ngx_priv_math_acc5_size(size_t total, size_t a, size_t b, size_t c, size_t d,
    size_t e)
{
    return ngx_priv_math_sat_add_size(
               ngx_priv_math_acc4_size(total, a, b, c, d), e);
}


static inline int
ngx_priv_math_align_up_size(size_t size, size_t alignment, size_t *result)
{
    size_t  adjusted;

    if (alignment == 0 || (alignment & (alignment - 1)) != 0) {
        *result = NGX_MATH_SIZE_SENTINEL;
        return -1;
    }

    if (ngx_priv_math_add_size(size, alignment - 1, &adjusted) != 0) {
        *result = NGX_MATH_SIZE_SENTINEL;
        return -1;
    }

    *result = adjusted & ~(alignment - 1);
    return 0;
}


#endif /* NGX_MATH_H_INCLUDED */

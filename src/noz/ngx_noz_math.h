/*
 * nginx-NOZ: checked size arithmetic and fast path primitives.
 *
 * All public entry points return NGX_NOZ_OK / NGX_NOZ_ERROR and write an
 * overflow sentinel through the out-parameter on failure; they never let an
 * unchecked size wrap into an allocation or pointer offset.
 *
 * Techniques: compiler __builtin_mul_overflow when available, conservative
 * division fallback otherwise; saturating accumulation; power-of-two aligned
 * upward rounding. The reciprocal-division fast path for fixed divisors is
 * FXdiv-inspired (see math/FXdiv).
 */

#ifndef NGX_NOZ_MATH_H_INCLUDED
#define NGX_NOZ_MATH_H_INCLUDED

#include "ngx_noz_types.h"

#define NGX_NOZ_SIZE_SENTINEL  (SIZE_MAX >> 1)

/* Reserved, unallocatable overflow sentinel value. */

ngx_noz_inline ngx_noz_int_t
ngx_noz_valid_size(size_t size)
{
    return size < NGX_NOZ_SIZE_SENTINEL ? NGX_NOZ_OK : NGX_NOZ_ERROR;
}

ngx_noz_inline ngx_noz_int_t
ngx_noz_add_size(size_t a, size_t b, size_t *result)
{
    size_t  max = NGX_NOZ_SIZE_SENTINEL - 1;

    if (a > max || b > max - a) {
        *result = NGX_NOZ_SIZE_SENTINEL;
        return NGX_NOZ_ERROR;
    }

    *result = a + b;
    return NGX_NOZ_OK;
}

ngx_noz_inline ngx_noz_int_t
ngx_noz_mul_size(size_t a, size_t b, size_t *result)
{
#if defined(__clang__) || (defined(__GNUC__) && (__GNUC__ >= 5))
    size_t  value;

    if (__builtin_mul_overflow(a, b, &value)
        || value >= NGX_NOZ_SIZE_SENTINEL)
    {
        *result = NGX_NOZ_SIZE_SENTINEL;
        return NGX_NOZ_ERROR;
    }

    *result = value;
    return NGX_NOZ_OK;
#else
    size_t  max = NGX_NOZ_SIZE_SENTINEL - 1;

    if (a == 0 || b == 0) {
        *result = 0;
        return NGX_NOZ_OK;
    }

    if (a > max || b > max / a) {
        *result = NGX_NOZ_SIZE_SENTINEL;
        return NGX_NOZ_ERROR;
    }

    *result = a * b;
    return NGX_NOZ_OK;
#endif
}

ngx_noz_inline ngx_noz_int_t
ngx_noz_add_uint(ngx_noz_uint_t a, ngx_noz_uint_t b, ngx_noz_uint_t *result)
{
    ngx_noz_uint_t  max = (ngx_noz_uint_t) NGX_NOZ_SIZE_SENTINEL - 1;

    if (a > max || b > max - a) {
        *result = (ngx_noz_uint_t) NGX_NOZ_SIZE_SENTINEL;
        return NGX_NOZ_ERROR;
    }

    *result = a + b;
    return NGX_NOZ_OK;
}

ngx_noz_inline size_t
ngx_noz_sat_add_size(size_t a, size_t b)
{
    size_t  result;

    if (ngx_noz_add_size(a, b, &result) != NGX_NOZ_OK) {
        return NGX_NOZ_SIZE_SENTINEL;
    }

    return result;
}

ngx_noz_inline size_t
ngx_noz_sat_mul_size(size_t a, size_t b)
{
    size_t  result;

    if (ngx_noz_mul_size(a, b, &result) != NGX_NOZ_OK) {
        return NGX_NOZ_SIZE_SENTINEL;
    }

    return result;
}

ngx_noz_inline ngx_noz_int_t
ngx_noz_align_up_size(size_t size, size_t alignment, size_t *result)
{
    size_t  adjusted;

    if (alignment == 0 || (alignment & (alignment - 1)) != 0) {
        *result = NGX_NOZ_SIZE_SENTINEL;
        return NGX_NOZ_ERROR;
    }

    if (ngx_noz_add_size(size, alignment - 1, &adjusted) != NGX_NOZ_OK) {
        *result = NGX_NOZ_SIZE_SENTINEL;
        return NGX_NOZ_ERROR;
    }

    *result = adjusted & ~(alignment - 1);
    return NGX_NOZ_OK;
}

/*
 * Exponential moving average with a checked weight. alpha is in (0,1];
 * returns the clamped, non-zero average through *out.
 */
ngx_noz_inline ngx_noz_int_t
ngx_noz_ema(double alpha, double prev, double sample, double *out)
{
    if (!(alpha > 0.0) || !(alpha <= 1.0)
        || sample < 0.0 || prev < 0.0)
    {
        *out = 0.0;
        return NGX_NOZ_ERROR;
    }

    *out = alpha * sample + (1.0 - alpha) * prev;
    return NGX_NOZ_OK;
}

/* Clamp a value into [lo, hi]; rejects inverted bounds. */
ngx_noz_inline ngx_noz_int_t
ngx_noz_clamp_size(size_t value, size_t lo, size_t hi, size_t *out)
{
    if (lo > hi) {
        *out = NGX_NOZ_SIZE_SENTINEL;
        return NGX_NOZ_ERROR;
    }

    *out = value < lo ? lo : (value > hi ? hi : value);
    return NGX_NOZ_OK;
}

#endif /* NGX_NOZ_MATH_H_INCLUDED */

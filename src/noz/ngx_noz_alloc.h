/*
 * nginx-NOZ: allocation / admission policy engine.
 *
 * A small header-only set of deterministic, overflow-safe capacity policies
 * distilled from the Lifox memory-admission work:
 *
 *   - exact block/page rounding and fixed slack accounting;
 *   - geometric growth with a hard ceiling and a minimum requirement;
 *   - floored half grants (a reduced grant is never reported as zero);
 *   - weighted budget shares with a floor;
 *   - hysteresis to avoid resize flapping near a boundary;
 *   - full / half / deny admission against soft budget and hard cap;
 *   - rejection-sampling threshold for unbiased bounded randomness.
 *
 * Every size entry point checks arithmetic before it wraps. Policies return
 * values; they never allocate, so they can be shared by pools, buffers and
 * connection admission without owning memory.
 */

#ifndef NGX_NOZ_ALLOC_H_INCLUDED
#define NGX_NOZ_ALLOC_H_INCLUDED

#include "ngx_noz_math.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    NGX_NOZ_ADMIT_FULL = 0,
    NGX_NOZ_ADMIT_HALF = 1,
    NGX_NOZ_ADMIT_DENY = 2
} ngx_noz_admit_t;

/* Round n up to a whole number of `unit` blocks. unit may be any positive. */
ngx_noz_inline ngx_noz_int_t
ngx_noz_alloc_ceil_units(size_t n, size_t unit, size_t *out)
{
    size_t  biased;

    if (out == NULL || unit == 0) {
        return NGX_NOZ_ERROR;
    }

    if (n == 0) {
        *out = 0;
        return NGX_NOZ_OK;
    }

    if (ngx_noz_add_size(n, unit - 1, &biased) != NGX_NOZ_OK) {
        *out = NGX_NOZ_SIZE_SENTINEL;
        return NGX_NOZ_ERROR;
    }

    *out = biased / unit;
    return NGX_NOZ_OK;
}

/* Add a fixed protocol/terminator slack (e.g. '=', CRLF, NUL) with checks. */
ngx_noz_inline ngx_noz_int_t
ngx_noz_alloc_with_slack(size_t content, size_t slack, size_t *out)
{
    if (out == NULL) {
        return NGX_NOZ_ERROR;
    }

    return ngx_noz_add_size(content, slack, out);
}

/*
 * Geometric next capacity. Starting from `cur`, grow by num/den (e.g. 3/2),
 * but never below `min_need` and never above `hard`. Returns ERROR when the
 * minimum requirement itself exceeds the hard ceiling or arithmetic wraps.
 */
ngx_noz_inline ngx_noz_int_t
ngx_noz_alloc_grow_geometric(size_t cur, size_t min_need,
    size_t num, size_t den, size_t hard, size_t *out)
{
    size_t  scaled, base, target;

    if (out == NULL || den == 0 || num < den || hard == 0
        || min_need > hard)
    {
        if (out != NULL) {
            *out = NGX_NOZ_SIZE_SENTINEL;
        }
        return NGX_NOZ_ERROR;
    }

    if (ngx_noz_mul_size(cur, num, &scaled) != NGX_NOZ_OK) {
        /* cur*num can exceed the safe range even though /den would fit;
         * fall back to a division-first approximation. */
        if (ngx_noz_mul_size(cur / den, num, &base) != NGX_NOZ_OK) {
            *out = NGX_NOZ_SIZE_SENTINEL;
            return NGX_NOZ_ERROR;
        }
    } else {
        base = scaled / den;
    }

    target = base < min_need ? min_need : base;

    if (target < cur) {
        target = cur;
    }

    if (target > hard) {
        target = hard;
    }

    if (target < min_need) {
        *out = NGX_NOZ_SIZE_SENTINEL;
        return NGX_NOZ_ERROR;
    }

    *out = target;
    return NGX_NOZ_OK;
}

/*
 * A throttled grant is at least one unit for any positive request, so callers
 * that interpret a smaller capacity as failure do not spin on zero growth.
 */
ngx_noz_inline size_t
ngx_noz_alloc_grant_floor_half(size_t request)
{
    if (request == 0) {
        return 0;
    }

    return request / 2 < 1 ? 1 : request / 2;
}

/* Weighted share of `total`, floored at `floor`; weight_sum must be > 0. */
ngx_noz_inline ngx_noz_int_t
ngx_noz_alloc_weighted_share(size_t total, size_t weight, size_t weight_sum,
    size_t floor, size_t *out)
{
    size_t  product, share;

    if (out == NULL || weight_sum == 0) {
        return NGX_NOZ_ERROR;
    }

    if (ngx_noz_mul_size(total, weight, &product) != NGX_NOZ_OK) {
        *out = NGX_NOZ_SIZE_SENTINEL;
        return NGX_NOZ_ERROR;
    }

    share = product / weight_sum;
    *out = share < floor ? floor : share;
    return NGX_NOZ_OK;
}

/*
 * Deadband hysteresis: hold the previous value while the proposed move is
 * within `deadband`; otherwise accept the candidate. Prevents resize/EMA
 * flapping from small oscillations near a boundary.
 */
ngx_noz_inline size_t
ngx_noz_alloc_hysteresis(size_t prev, size_t candidate, size_t deadband)
{
    size_t  diff = candidate >= prev ? candidate - prev : prev - candidate;

    return diff <= deadband ? prev : candidate;
}

/*
 * Admission decision against a soft budget and a hard ceiling.
 * FULL  : fits the budget, or a currently-low holder may fill to hard.
 * HALF  : only a reduced grant is advisable (bulk growth / brk-style).
 * DENY  : would overflow or cross the hard ceiling.
 *
 * `held` and `request` are in the same unit (bytes, pages or slots).
 */
ngx_noz_inline ngx_noz_admit_t
ngx_noz_alloc_admission(size_t held, size_t request,
    size_t budget, size_t hard)
{
    size_t  projected;

    if (request == 0 || hard < budget) {
        return NGX_NOZ_ADMIT_DENY;
    }

    if (held > NGX_NOZ_SIZE_SENTINEL - request
        || ngx_noz_add_size(held, request, &projected) != NGX_NOZ_OK)
    {
        return NGX_NOZ_ADMIT_DENY;
    }

    if (projected <= budget) {
        return NGX_NOZ_ADMIT_FULL;
    }

    if (held < budget && projected <= hard) {
        return NGX_NOZ_ADMIT_FULL;
    }

    if (held < hard && projected <= hard) {
        return NGX_NOZ_ADMIT_HALF;
    }

    return NGX_NOZ_ADMIT_DENY;
}

/*
 * Rejection-sampling threshold for an unbiased value in [0, bound).
 * Draws below the threshold must be discarded. For power-of-two bounds the
 * threshold is zero because the modulus is exact.
 */
ngx_noz_inline ngx_noz_uint_t
ngx_noz_alloc_reject_threshold32(ngx_noz_uint_t bound)
{
    if (bound == 0) {
        return 0;
    }

    return (ngx_noz_uint_t) ((0U - bound) % bound);
}

#ifdef __cplusplus
}
#endif

#endif /* NGX_NOZ_ALLOC_H_INCLUDED */

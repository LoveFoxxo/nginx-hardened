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

/* Cost of a power-of-two allocation order: 1 << order units, checked. */
ngx_noz_inline ngx_noz_int_t
ngx_noz_alloc_order_units(unsigned int order, size_t *out)
{
    if (out == NULL || order >= sizeof(size_t) * 8 - 1) {
        if (out != NULL) {
            *out = NGX_NOZ_SIZE_SENTINEL;
        }
        return NGX_NOZ_ERROR;
    }

    *out = (size_t) 1 << order;
    return NGX_NOZ_OK;
}

/*
 * Fractional budget: total * num / den, raised to `floor`.
 * Mirrors ring0 "available/4 or /8" and ring3 "available*3/4" shares while
 * failing closed on zero denominator or multiplication overflow.
 */
ngx_noz_inline ngx_noz_int_t
ngx_noz_alloc_fraction_budget(size_t total, size_t num, size_t den,
    size_t floor, size_t *out)
{
    size_t  product, share;

    if (out == NULL || den == 0) {
        return NGX_NOZ_ERROR;
    }

    if (ngx_noz_mul_size(total, num, &product) != NGX_NOZ_OK) {
        *out = NGX_NOZ_SIZE_SENTINEL;
        return NGX_NOZ_ERROR;
    }

    share = product / den;
    *out = share < floor ? floor : share;
    return NGX_NOZ_OK;
}

/* Hard ceiling derived as a multiple of the soft budget, checked. */
ngx_noz_inline ngx_noz_int_t
ngx_noz_alloc_hard_from_budget(size_t budget, size_t multiplier, size_t *out)
{
    if (out == NULL || multiplier == 0) {
        return NGX_NOZ_ERROR;
    }

    return ngx_noz_mul_size(budget, multiplier, out);
}

/*
 * Explicit shrink-to-headroom grant. Given a holder at `held` and a desired
 * `request`, return the largest grant that stays within `hard`; zero when no
 * headroom exists. Callers that cannot shorten a request (e.g. a fixed-length
 * mapping) must treat a result below request as rejection instead.
 */
ngx_noz_inline size_t
ngx_noz_alloc_grant_to_headroom(size_t held, size_t request, size_t hard)
{
    size_t  headroom;

    if (request == 0 || held >= hard) {
        return 0;
    }

    headroom = hard - held;
    return request < headroom ? request : headroom;
}

/*
 * Length of shard `index` when splitting `total` bytes into fixed `unit`
 * shards: min(unit, total - index*unit). Returns ERROR when index starts past
 * the end or index*unit overflows. This is the last-block boundary correction
 * that avoids allocating/processing one phantom extra shard.
 */
ngx_noz_inline ngx_noz_int_t
ngx_noz_alloc_shard_length(size_t total, size_t unit, size_t index,
    size_t *out)
{
    size_t  start, remaining;

    if (out == NULL || unit == 0) {
        return NGX_NOZ_ERROR;
    }

    if (ngx_noz_mul_size(index, unit, &start) != NGX_NOZ_OK
        || start >= total)
    {
        *out = 0;
        return NGX_NOZ_ERROR;
    }

    remaining = total - start;
    *out = remaining < unit ? remaining : unit;
    return NGX_NOZ_OK;
}

/*
 * Proportional dynamic slack: a margin of content*num/den, floored at
 * `min_slack` (the protocol's fixed terminators). Used when the required slack
 * grows with variable-length fields while keeping a small absolute floor.
 */
ngx_noz_inline ngx_noz_int_t
ngx_noz_alloc_dynamic_slack(size_t content, size_t num, size_t den,
    size_t min_slack, size_t *out)
{
    size_t  proportional;

    if (out == NULL || den == 0) {
        return NGX_NOZ_ERROR;
    }

    if (ngx_noz_alloc_fraction_budget(content, num, den, 0, &proportional)
        != NGX_NOZ_OK)
    {
        *out = NGX_NOZ_SIZE_SENTINEL;
        return NGX_NOZ_ERROR;
    }

    *out = proportional < min_slack ? min_slack : proportional;
    return NGX_NOZ_OK;
}

/*
 * Admission decision for buffering one known-length HTTP request body in a
 * single memory buffer instead of spilling to a temporary file.
 *
 * Returns the exact granted buffer size (== need) only when all hold:
 *   - the feature is enabled (per_request_max > 0 and budget > 0);
 *   - the body is larger than the stock slack threshold (small bodies already
 *     get an exact buffer through the normal path);
 *   - it fits the per-request hard cap and the per-worker in-flight budget;
 *   - FULL admission and full headroom are available.
 * Otherwise returns 0 and the caller must use its stock streaming/spill path.
 *
 * `threshold` is the stock expanded client_body_buffer_size used to decide
 * the small-body exact allocation; `held` is the worker's current granted
 * bytes and is maintained with a pool cleanup by the nginx call site.
 */
ngx_noz_inline size_t
ngx_noz_body_memory_grant(size_t held, size_t need, size_t threshold,
    size_t per_request_max, size_t budget)
{
    if (per_request_max == 0 || budget == 0 || need == 0
        || threshold >= NGX_NOZ_SIZE_SENTINEL || need <= threshold
        || need > per_request_max || need > budget)
    {
        return 0;
    }

    if (ngx_noz_alloc_admission(held, need, budget, budget)
        != NGX_NOZ_ADMIT_FULL)
    {
        return 0;
    }

    if (ngx_noz_alloc_grant_to_headroom(held, need, budget) != need) {
        return 0;
    }

    return need;
}

#ifdef __cplusplus
}
#endif

#endif /* NGX_NOZ_ALLOC_H_INCLUDED */

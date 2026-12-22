/*
 * nginx-NOZ: dynamic HTTP connection pool.
 *
 * Free slots are tracked on a LIFO free-stack so acquire/release are O(1)
 * instead of scanning every connection for a free slot. Capacity grows
 * geometrically up to a hard maximum; every capacity x element-size product
 * goes through the checked math layer. Admission is decided by a watermark
 * against current load, not by a full traversal.
 */

#ifndef NGX_NOZ_POOL_H_INCLUDED
#define NGX_NOZ_POOL_H_INCLUDED

#include "ngx_noz_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ngx_noz_pool_s  ngx_noz_pool_t;

/*
 * Create a pool holding at least `initial` slots and never exceeding
 * `max` slots. `initial` must be <= `max`. Returns NULL on failure.
 */
ngx_noz_pool_t *ngx_noz_pool_create(size_t initial, size_t max);

/*
 * Acquire a free slot and bind it to `conn`. On success the slot index is
 * returned through *slot. Returns NGX_NOZ_ERROR when the pool is exhausted,
 * arguments are invalid, or growth overflow is rejected.
 */
ngx_noz_int_t ngx_noz_pool_acquire(ngx_noz_pool_t *pool,
    ngx_noz_uint_t *slot, void *conn);

/* Release a slot previously acquired by index. */
ngx_noz_int_t ngx_noz_pool_release(ngx_noz_pool_t *pool,
    ngx_noz_uint_t slot);

/*
 * Admission decision: NGX_NOZ_OK if `requested` more connections fit under
 * the pool watermark, NGX_NOZ_DECLINED otherwise. Does not mutate state.
 */
ngx_noz_int_t ngx_noz_pool_admit(const ngx_noz_pool_t *pool,
    size_t requested);

size_t ngx_noz_pool_busy(const ngx_noz_pool_t *pool);
size_t ngx_noz_pool_capacity(const ngx_noz_pool_t *pool);
size_t ngx_noz_pool_max(const ngx_noz_pool_t *pool);

void ngx_noz_pool_destroy(ngx_noz_pool_t *pool);

#ifdef __cplusplus
}
#endif

#endif /* NGX_NOZ_POOL_H_INCLUDED */

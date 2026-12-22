/*
 * nginx-NOZ: stream / HTTP chunk dynamic adjustment.
 *
 * The next transfer chunk size tracks recent observed segment sizes with an
 * exponential moving average, then clamps the result into a configured
 * [min, max] band. Sizes never escape the band, and the EMA rejects
 * negative or out-of-range samples.
 */

#ifndef NGX_NOZ_CHUNK_H_INCLUDED
#define NGX_NOZ_CHUNK_H_INCLUDED

#include "ngx_noz_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    size_t  min;
    size_t  max;
    size_t  last;
    size_t  deadband;
    double  ema;
    double  alpha;
} ngx_noz_chunk_t;

/*
 * Initialize the controller. `initial` seeds the average; it is clamped to
 * [min, max]. `alpha` is the EMA weight in (0, 1].
 */
ngx_noz_int_t ngx_noz_chunk_init(ngx_noz_chunk_t *c, size_t min, size_t max,
    size_t initial, double alpha);

/*
 * Set the output deadband. A newly computed size within `deadband` of the
 * last emitted size is held to avoid resize flapping; 0 disables holding.
 */
void ngx_noz_chunk_set_deadband(ngx_noz_chunk_t *c, size_t deadband);

/* Observe a delivered segment size and return the recommended next chunk. */
size_t ngx_noz_chunk_next(ngx_noz_chunk_t *c, size_t observed);

#ifdef __cplusplus
}
#endif

#endif /* NGX_NOZ_CHUNK_H_INCLUDED */

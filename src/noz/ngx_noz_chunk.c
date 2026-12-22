#include "ngx_noz_chunk.h"
#include "ngx_noz_math.h"

ngx_noz_int_t
ngx_noz_chunk_init(ngx_noz_chunk_t *c, size_t min, size_t max,
    size_t initial, double alpha)
{
    size_t  seed;

    if (c == NULL || min == 0 || min > max) {
        return NGX_NOZ_ERROR;
    }

    if (!(alpha > 0.0) || !(alpha <= 1.0)) {
        return NGX_NOZ_ERROR;
    }

    if (ngx_noz_clamp_size(initial, min, max, &seed) != NGX_NOZ_OK) {
        return NGX_NOZ_ERROR;
    }

    c->min = min;
    c->max = max;
    c->alpha = alpha;
    c->ema = (double) seed;
    return NGX_NOZ_OK;
}

size_t
ngx_noz_chunk_next(ngx_noz_chunk_t *c, size_t observed)
{
    double  smoothed;
    size_t  clamped;

    if (c == NULL) {
        return 0;
    }

    if (ngx_noz_ema(c->alpha, c->ema, (double) observed, &smoothed)
        != NGX_NOZ_OK)
    {
        smoothed = c->ema;
    }

    if (ngx_noz_clamp_size((size_t) smoothed, c->min, c->max, &clamped)
        != NGX_NOZ_OK)
    {
        return c->min;
    }

    c->ema = (double) clamped;
    return clamped;
}

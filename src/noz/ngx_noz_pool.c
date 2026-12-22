#include "ngx_noz_pool.h"
#include "ngx_noz_math.h"

#include <stdlib.h>
#include <string.h>

typedef struct {
    void            *conn;
    ngx_noz_flag_t  busy;
} ngx_noz_pool_slot_t;

struct ngx_noz_pool_s {
    ngx_noz_pool_slot_t  *slots;
    ngx_noz_uint_t       *free_stack;
    size_t                capacity;
    size_t                max;
    size_t                busy;
    size_t                free_top;
};

static size_t
ngx_noz_pool_watermark(const ngx_noz_pool_t *pool)
{
    /* 80% of the hard maximum, kept conservative. */
    return pool->max - pool->max / 5;
}

static ngx_noz_int_t
ngx_noz_pool_grow(ngx_noz_pool_t *pool)
{
    size_t               new_cap, i;
    ngx_noz_pool_slot_t *slots;
    ngx_noz_uint_t       *free_stack;

    if (pool->capacity >= pool->max) {
        return NGX_NOZ_ERROR;
    }

    new_cap = pool->capacity * 2;
    if (new_cap > pool->max) {
        new_cap = pool->max;
    }

    if (ngx_noz_valid_size(new_cap) != NGX_NOZ_OK) {
        return NGX_NOZ_ERROR;
    }

    slots = (ngx_noz_pool_slot_t *) realloc(pool->slots,
        new_cap * sizeof(ngx_noz_pool_slot_t));
    if (slots == NULL) {
        return NGX_NOZ_ERROR;
    }
    pool->slots = slots;

    free_stack = (ngx_noz_uint_t *) realloc(pool->free_stack,
        new_cap * sizeof(ngx_noz_uint_t));
    if (free_stack == NULL) {
        return NGX_NOZ_ERROR;
    }
    pool->free_stack = free_stack;

    for (i = pool->capacity; i < new_cap; i++) {
        pool->slots[i].conn = NULL;
        pool->slots[i].busy = 0;
        pool->free_stack[pool->free_top++] = (ngx_noz_uint_t) i;
    }

    pool->capacity = new_cap;
    return NGX_NOZ_OK;
}

ngx_noz_pool_t *
ngx_noz_pool_create(size_t initial, size_t max)
{
    ngx_noz_pool_t  *pool;
    size_t           i;

    if (initial == 0 || max == 0 || initial > max) {
        return NULL;
    }

    pool = (ngx_noz_pool_t *) calloc(1, sizeof(ngx_noz_pool_t));
    if (pool == NULL) {
        return NULL;
    }

    pool->slots = (ngx_noz_pool_slot_t *) calloc(initial,
        sizeof(ngx_noz_pool_slot_t));
    pool->free_stack = (ngx_noz_uint_t *) malloc(initial *
        sizeof(ngx_noz_uint_t));

    if (pool->slots == NULL || pool->free_stack == NULL) {
        ngx_noz_pool_destroy(pool);
        return NULL;
    }

    pool->capacity = initial;
    pool->max = max;
    pool->free_top = 0;

    for (i = 0; i < initial; i++) {
        pool->free_stack[pool->free_top++] = (ngx_noz_uint_t) i;
    }

    return pool;
}

ngx_noz_int_t
ngx_noz_pool_acquire(ngx_noz_pool_t *pool, ngx_noz_uint_t *slot, void *conn)
{
    if (pool == NULL || slot == NULL) {
        return NGX_NOZ_ERROR;
    }

    if (pool->free_top == 0) {
        if (ngx_noz_pool_grow(pool) != NGX_NOZ_OK) {
            return NGX_NOZ_ERROR;
        }
    }

    if (pool->free_top == 0) {
        return NGX_NOZ_ERROR;
    }

    *slot = pool->free_stack[--pool->free_top];
    pool->slots[*slot].conn = conn;
    pool->slots[*slot].busy = 1;
    pool->busy++;
    return NGX_NOZ_OK;
}

ngx_noz_int_t
ngx_noz_pool_release(ngx_noz_pool_t *pool, ngx_noz_uint_t slot)
{
    if (pool == NULL || slot >= pool->capacity) {
        return NGX_NOZ_ERROR;
    }

    if (!pool->slots[slot].busy) {
        return NGX_NOZ_ERROR;
    }

    pool->slots[slot].busy = 0;
    pool->slots[slot].conn = NULL;
    pool->busy--;
    pool->free_stack[pool->free_top++] = slot;
    return NGX_NOZ_OK;
}

ngx_noz_int_t
ngx_noz_pool_admit(const ngx_noz_pool_t *pool, size_t requested)
{
    size_t  projected, wm;

    if (pool == NULL || requested == 0) {
        return NGX_NOZ_ERROR;
    }

    if (ngx_noz_add_size(pool->busy, requested, &projected) != NGX_NOZ_OK) {
        return NGX_NOZ_DECLINED;
    }

    wm = ngx_noz_pool_watermark(pool);
    return projected <= wm ? NGX_NOZ_OK : NGX_NOZ_DECLINED;
}

size_t
ngx_noz_pool_busy(const ngx_noz_pool_t *pool)
{
    return pool ? pool->busy : 0;
}

size_t
ngx_noz_pool_capacity(const ngx_noz_pool_t *pool)
{
    return pool ? pool->capacity : 0;
}

size_t
ngx_noz_pool_max(const ngx_noz_pool_t *pool)
{
    return pool ? pool->max : 0;
}

void
ngx_noz_pool_destroy(ngx_noz_pool_t *pool)
{
    if (pool == NULL) {
        return;
    }

    free(pool->free_stack);
    free(pool->slots);
    free(pool);
}

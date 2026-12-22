/*
 * nginx-NOZ: dynamic event/handler registry.
 *
 * Event-triggered handlers are registered under a stable numeric key and
 * dispatched by open-addressing hash (O(1) average register/lookup) instead
 * of a linear scan over a module list. Registration and lookup never return
 * an unchecked index; a missing key resolves to NULL.
 */

#ifndef NGX_NOZ_REGISTRY_H_INCLUDED
#define NGX_NOZ_REGISTRY_H_INCLUDED

#include "ngx_noz_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ngx_noz_registry_s  ngx_noz_registry_t;

/*
 * Create a registry with at least `capacity` slots. Returns NULL on
 * allocation failure or when capacity is 0.
 */
ngx_noz_registry_t *ngx_noz_registry_create(ngx_noz_uint_t capacity);

/*
 * Register (or replace) the handler for `key`. `name` is copied; it may be
 * NULL. Returns NGX_NOZ_OK on success, NGX_NOZ_ERROR on bad arguments or
 * allocation failure.
 */
ngx_noz_int_t ngx_noz_registry_register(ngx_noz_registry_t *reg,
    ngx_noz_uint_t key, void *handler, const char *name);

/* Look up the handler for `key`; NULL when the key is not registered. */
void *ngx_noz_registry_lookup(const ngx_noz_registry_t *reg,
    ngx_noz_uint_t key);

/* Read back the registration name for `key`; NULL when absent. */
const char *ngx_noz_registry_name(const ngx_noz_registry_t *reg,
    ngx_noz_uint_t key);

ngx_noz_uint_t ngx_noz_registry_count(const ngx_noz_registry_t *reg);

void ngx_noz_registry_destroy(ngx_noz_registry_t *reg);

#ifdef __cplusplus
}
#endif

#endif /* NGX_NOZ_REGISTRY_H_INCLUDED */

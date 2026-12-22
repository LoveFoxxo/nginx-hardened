#include "ngx_noz_registry.h"
#include "ngx_noz_math.h"

#include <stdlib.h>
#include <string.h>

typedef struct {
    ngx_noz_uint_t   key;
    void            *handler;
    char            *name;
    ngx_noz_flag_t   used;
} ngx_noz_reg_entry_t;

struct ngx_noz_registry_s {
    ngx_noz_reg_entry_t  *entries;
    ngx_noz_uint_t        capacity;
    ngx_noz_uint_t        count;
};

static ngx_noz_uint_t
ngx_noz_hash_key(ngx_noz_uint_t key)
{
    ngx_noz_uint_t  h = 1469598103934665603U;
    ngx_noz_uint_t  c = 1099511628211U;
    unsigned        i;

    for (i = 0; i < sizeof(ngx_noz_uint_t); i++) {
        h ^= (key >> (8 * i)) & 0xffU;
        h *= c;
    }

    return h;
}

static ngx_noz_uint_t
ngx_noz_pow2_ceil(ngx_noz_uint_t v)
{
    ngx_noz_uint_t  p = 4;

    while (p < v) {
        p <<= 1;
    }

    return p;
}

static char *
ngx_noz_dup_name(const char *name)
{
    size_t  len;
    char   *copy;

    if (name == NULL) {
        return NULL;
    }

    len = strlen(name);
    if (len == 0 || len > 4096) {
        return NULL;
    }

    copy = (char *) malloc(len + 1);
    if (copy == NULL) {
        return NULL;
    }

    memcpy(copy, name, len + 1);
    return copy;
}

static ngx_noz_int_t
ngx_noz_registry_rehash(ngx_noz_registry_t *reg, ngx_noz_uint_t new_cap)
{
    ngx_noz_reg_entry_t  *old, *oe;
    ngx_noz_uint_t        old_cap, i, mask, idx, probe;

    old = reg->entries;
    old_cap = reg->capacity;

    reg->entries = (ngx_noz_reg_entry_t *) calloc(new_cap,
        sizeof(ngx_noz_reg_entry_t));

    if (reg->entries == NULL) {
        reg->entries = old;
        return NGX_NOZ_ERROR;
    }

    reg->capacity = new_cap;
    mask = new_cap - 1;

    for (i = 0; i < old_cap; i++) {
        oe = &old[i];
        if (!oe->used) {
            continue;
        }

        idx = ngx_noz_hash_key(oe->key) & mask;
        for (probe = 0; probe < new_cap; probe++) {
            ngx_noz_reg_entry_t  *ne = &reg->entries[(idx + probe) & mask];

            if (!ne->used) {
                ne->used = 1;
                ne->key = oe->key;
                ne->handler = oe->handler;
                ne->name = oe->name;  /* ownership transfers */
                break;
            }
        }
    }

    free(old);
    return NGX_NOZ_OK;
}

ngx_noz_registry_t *
ngx_noz_registry_create(ngx_noz_uint_t capacity)
{
    ngx_noz_registry_t  *reg;
    size_t               cap;

    if (capacity == 0) {
        return NULL;
    }

    cap = ngx_noz_pow2_ceil(capacity);

    reg = (ngx_noz_registry_t *) calloc(1, sizeof(ngx_noz_registry_t));
    if (reg == NULL) {
        return NULL;
    }

    reg->entries = (ngx_noz_reg_entry_t *) calloc(cap,
        sizeof(ngx_noz_reg_entry_t));

    if (reg->entries == NULL) {
        free(reg);
        return NULL;
    }

    reg->capacity = cap;
    reg->count = 0;
    return reg;
}

ngx_noz_int_t
ngx_noz_registry_register(ngx_noz_registry_t *reg, ngx_noz_uint_t key,
    void *handler, const char *name)
{
    ngx_noz_uint_t  mask, idx, probe;
    char           *copy;

    if (reg == NULL || handler == NULL) {
        return NGX_NOZ_ERROR;
    }

    copy = ngx_noz_dup_name(name);
    if (name != NULL && copy == NULL) {
        return NGX_NOZ_ERROR;
    }

    mask = reg->capacity - 1;
    idx = ngx_noz_hash_key(key) & mask;

    for (probe = 0; probe < reg->capacity; probe++) {
        ngx_noz_reg_entry_t  *e = &reg->entries[(idx + probe) & mask];

        if (!e->used) {
            break;
        }

        if (e->key == key) {
            free(e->name);
            e->name = copy;
            e->handler = handler;
            return NGX_NOZ_OK;
        }
    }

    /* Grow when the load factor reaches 0.7. */
    if (reg->count * 10 >= reg->capacity * 7) {
        if (ngx_noz_registry_rehash(reg, reg->capacity * 2) != NGX_NOZ_OK) {
            free(copy);
            return NGX_NOZ_ERROR;
        }
        mask = reg->capacity - 1;
        idx = ngx_noz_hash_key(key) & mask;
    }

    for (probe = 0; probe < reg->capacity; probe++) {
        ngx_noz_reg_entry_t  *e = &reg->entries[(idx + probe) & mask];

        if (!e->used) {
            e->used = 1;
            e->key = key;
            e->handler = handler;
            e->name = copy;
            reg->count++;
            return NGX_NOZ_OK;
        }
    }

    free(copy);
    return NGX_NOZ_ERROR;
}

void *
ngx_noz_registry_lookup(const ngx_noz_registry_t *reg, ngx_noz_uint_t key)
{
    ngx_noz_uint_t  mask, idx, probe;

    if (reg == NULL) {
        return NULL;
    }

    mask = reg->capacity - 1;
    idx = ngx_noz_hash_key(key) & mask;

    for (probe = 0; probe < reg->capacity; probe++) {
        const ngx_noz_reg_entry_t  *e = &reg->entries[(idx + probe) & mask];

        if (!e->used) {
            return NULL;
        }

        if (e->key == key) {
            return e->handler;
        }
    }

    return NULL;
}

const char *
ngx_noz_registry_name(const ngx_noz_registry_t *reg, ngx_noz_uint_t key)
{
    ngx_noz_uint_t  mask, idx, probe;

    if (reg == NULL) {
        return NULL;
    }

    mask = reg->capacity - 1;
    idx = ngx_noz_hash_key(key) & mask;

    for (probe = 0; probe < reg->capacity; probe++) {
        const ngx_noz_reg_entry_t  *e = &reg->entries[(idx + probe) & mask];

        if (!e->used) {
            return NULL;
        }

        if (e->key == key) {
            return e->name;
        }
    }

    return NULL;
}

ngx_noz_uint_t
ngx_noz_registry_count(const ngx_noz_registry_t *reg)
{
    return reg ? reg->count : 0;
}

void
ngx_noz_registry_destroy(ngx_noz_registry_t *reg)
{
    ngx_noz_uint_t  i;

    if (reg == NULL) {
        return;
    }

    for (i = 0; i < reg->capacity; i++) {
        free(reg->entries[i].name);
    }

    free(reg->entries);
    free(reg);
}

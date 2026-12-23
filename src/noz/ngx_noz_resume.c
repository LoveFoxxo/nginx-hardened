#include "ngx_noz_resume.h"
#include "ngx_noz_crc.h"

static void
ngx_noz_put32(unsigned char *p, uint32_t v)
{
    p[0] = (unsigned char) (v & 0xffU);
    p[1] = (unsigned char) ((v >> 8) & 0xffU);
    p[2] = (unsigned char) ((v >> 16) & 0xffU);
    p[3] = (unsigned char) ((v >> 24) & 0xffU);
}

static void
ngx_noz_put64(unsigned char *p, uint64_t v)
{
    p[0] = (unsigned char) (v & 0xffU);
    p[1] = (unsigned char) ((v >> 8) & 0xffU);
    p[2] = (unsigned char) ((v >> 16) & 0xffU);
    p[3] = (unsigned char) ((v >> 24) & 0xffU);
    p[4] = (unsigned char) ((v >> 32) & 0xffU);
    p[5] = (unsigned char) ((v >> 40) & 0xffU);
    p[6] = (unsigned char) ((v >> 48) & 0xffU);
    p[7] = (unsigned char) ((v >> 56) & 0xffU);
}

static uint32_t
ngx_noz_get32(const unsigned char *p)
{
    return (uint32_t) p[0]
           | ((uint32_t) p[1] << 8)
           | ((uint32_t) p[2] << 16)
           | ((uint32_t) p[3] << 24);
}

static uint64_t
ngx_noz_get64(const unsigned char *p)
{
    return (uint64_t) p[0]
           | ((uint64_t) p[1] << 8)
           | ((uint64_t) p[2] << 16)
           | ((uint64_t) p[3] << 24)
           | ((uint64_t) p[4] << 32)
           | ((uint64_t) p[5] << 40)
           | ((uint64_t) p[6] << 48)
           | ((uint64_t) p[7] << 56);
}

ngx_noz_int_t
ngx_noz_resume_record(const ngx_noz_conn_state_t *in, unsigned char *buf,
    size_t cap, size_t *outlen)
{
    uint32_t  crc;

    if (in == NULL || buf == NULL || outlen == NULL
        || cap < NGX_NOZ_RECORD_BYTES)
    {
        if (outlen != NULL) {
            *outlen = 0;
        }
        return NGX_NOZ_ERROR;
    }

    ngx_noz_put32(buf, NGX_NOZ_RECORD_MAGIC);
    ngx_noz_put32(buf + 4, in->key);
    ngx_noz_put32(buf + 8, in->generation);
    ngx_noz_put32(buf + 12, in->state);
    ngx_noz_put64(buf + 16, in->rx);
    ngx_noz_put64(buf + 24, in->tx);

    crc = ngx_noz_crc32(buf, 32);
    ngx_noz_put32(buf + 32, crc);

    *outlen = NGX_NOZ_RECORD_BYTES;
    return NGX_NOZ_OK;
}

ngx_noz_int_t
ngx_noz_resume_restore(const unsigned char *buf, size_t len,
    uint32_t current_generation, ngx_noz_conn_state_t *out)
{
    uint32_t  magic, crc, stored;

    if (buf == NULL || out == NULL || len != NGX_NOZ_RECORD_BYTES) {
        return NGX_NOZ_ERROR;
    }

    magic = ngx_noz_get32(buf);
    if (magic != NGX_NOZ_RECORD_MAGIC) {
        return NGX_NOZ_ERROR;
    }

    stored = ngx_noz_get32(buf + 32);
    crc = ngx_noz_crc32(buf, 32);
    if (stored != crc) {
        return NGX_NOZ_ERROR;
    }

    out->key = ngx_noz_get32(buf + 4);
    out->generation = ngx_noz_get32(buf + 8);
    out->state = ngx_noz_get32(buf + 12);
    out->rx = ngx_noz_get64(buf + 16);
    out->tx = ngx_noz_get64(buf + 24);

    /* Monotonic generation: refuse to roll back to an older snapshot. */
    if (out->generation < current_generation) {
        return NGX_NOZ_DECLINED;
    }

    return NGX_NOZ_OK;
}

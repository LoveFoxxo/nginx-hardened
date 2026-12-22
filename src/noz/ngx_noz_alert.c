#include "ngx_noz_alert.h"
#include "ngx_noz_crc.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NGX_NOZ_ALERT_PREFIX_LEN  9   /* 8 CRC hex digits + '|' */
#define NGX_NOZ_ALERT_MSG_MAX     1024

static void
ngx_noz_alert_sanitize(char *dst, size_t cap, const char *src,
    int strip_pipe, size_t *out_len)
{
    size_t  i = 0;

    if (cap == 0) {
        if (out_len != NULL) {
            *out_len = 0;
        }
        return;
    }

    for (i = 0; i + 1 < cap && src != NULL && src[i] != '\0'; i++) {
        char  ch = src[i];

        if (ch == '\r' || ch == '\n' || (strip_pipe && ch == '|')) {
            ch = '_';
        }

        dst[i] = ch;
    }

    dst[i] = '\0';

    if (out_len != NULL) {
        *out_len = i;
    }
}

static int
ngx_noz_hex_value(char c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }

    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }

    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }

    return -1;
}

static void
ngx_noz_put_hex8(char *p, uint32_t v)
{
    static const char  hex[] = "0123456789abcdef";
    int                i;

    for (i = 7; i >= 0; i--) {
        p[i] = hex[v & 0xFU];
        v >>= 4;
    }
}

ngx_noz_int_t
ngx_noz_alert_encode(uint32_t generation, uint64_t unix_sec,
    const char *level, const char *message, char *out, size_t cap,
    size_t *out_len)
{
    char     safe_level[NGX_NOZ_ALERT_LEVEL_MAX + 1];
    char     safe_msg[NGX_NOZ_ALERT_MSG_MAX + 1];
    size_t   level_len, msg_len, body_cap, body_len, total;
    uint32_t crc;
    int      n;

    if (out_len != NULL) {
        *out_len = 0;
    }

    if (out == NULL || cap <= NGX_NOZ_ALERT_PREFIX_LEN
        || level == NULL || level[0] == '\0')
    {
        return NGX_NOZ_ERROR;
    }

    ngx_noz_alert_sanitize(safe_level, sizeof(safe_level), level, 1,
                           &level_len);
    ngx_noz_alert_sanitize(safe_msg, sizeof(safe_msg), message, 0, &msg_len);

    if (level_len == 0) {
        return NGX_NOZ_ERROR;
    }

    body_cap = cap - NGX_NOZ_ALERT_PREFIX_LEN;

    n = snprintf(out + NGX_NOZ_ALERT_PREFIX_LEN, body_cap,
                 "%lu|%llu|%s|%s",
                 (unsigned long) generation,
                 (unsigned long long) unix_sec,
                 safe_level, safe_msg);

    if (n < 0) {
        return NGX_NOZ_ERROR;
    }

    /* snprintf returns the would-be length; clamp to what was written. */
    body_len = ((size_t) n < body_cap) ? (size_t) n : body_cap - 1;

    crc = ngx_noz_crc32(out + NGX_NOZ_ALERT_PREFIX_LEN, body_len);
    ngx_noz_put_hex8(out, crc);
    out[8] = '|';

    total = NGX_NOZ_ALERT_PREFIX_LEN + body_len;

    if (out_len != NULL) {
        *out_len = total;
    }

    return NGX_NOZ_OK;
}

ngx_noz_int_t
ngx_noz_alert_decode(const char *line, size_t len, ngx_noz_alert_view_t *out)
{
    const char  *p, *body, *end, *sep;
    char        *endp;
    uint32_t     crc = 0, stored = 0;
    unsigned long        gen;
    unsigned long long   sec;
    int          i, hv;

    if (line == NULL || out == NULL || len < NGX_NOZ_ALERT_PREFIX_LEN + 1
        || line[8] != '|')
    {
        return NGX_NOZ_ERROR;
    }

    for (i = 0; i < 8; i++) {
        hv = ngx_noz_hex_value(line[i]);
        if (hv < 0) {
            return NGX_NOZ_ERROR;
        }
        stored = (stored << 4) | (uint32_t) hv;
    }

    body = line + NGX_NOZ_ALERT_PREFIX_LEN;
    len -= NGX_NOZ_ALERT_PREFIX_LEN;

    crc = ngx_noz_crc32(body, len);
    if (crc != stored) {
        return NGX_NOZ_ERROR;
    }

    end = body + len;
    p = body;

    /* generation */
    gen = strtoul(p, &endp, 10);
    if (endp == p || endp >= end || *endp != '|') {
        return NGX_NOZ_ERROR;
    }
    out->generation = (uint32_t) gen;
    p = endp + 1;

    /* unix seconds */
    sec = strtoull(p, &endp, 10);
    if (endp == p || endp >= end || *endp != '|') {
        return NGX_NOZ_ERROR;
    }
    out->unix_sec = (uint64_t) sec;
    p = endp + 1;

    /* level: up to next delimiter */
    sep = memchr(p, '|', (size_t) (end - p));
    if (sep == NULL || sep == p) {
        return NGX_NOZ_ERROR;
    }
    out->level = p;
    out->level_len = (size_t) (sep - p);

    /* message is everything after the third delimiter, may contain '|' */
    out->message = sep + 1;
    out->message_len = (size_t) (end - (sep + 1));

    return NGX_NOZ_OK;
}

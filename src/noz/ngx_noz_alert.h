/*
 * nginx-NOZ: durable alert spool frame codec.
 *
 * The sidecar alertd design keeps nginx workers non-blocking: a producer
 * (nginx fatal/alert hook, or the noz-alertd CLI) appends one line per alert
 * to a local spool file; a separate drain process verifies and forwards it.
 *
 * Each record is a single text line:
 *
 *     <crc32-hex>|<generation>|<unix-seconds>|<level>|<message>
 *
 * The CRC covers everything after the first '|'. CR/LF and field delimiters
 * in free-form text are normalized so a record always stays one line with a
 * fixed field count. A torn or corrupted line fails verification and is
 * skipped by the scanner instead of aborting the whole spool.
 */

#ifndef NGX_NOZ_ALERT_H_INCLUDED
#define NGX_NOZ_ALERT_H_INCLUDED

#include "ngx_noz_types.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define NGX_NOZ_ALERT_LINE_MAX  2048
#define NGX_NOZ_ALERT_LEVEL_MAX 16

typedef struct {
    uint32_t     generation;
    uint64_t     unix_sec;
    const char  *level;
    size_t       level_len;
    const char  *message;
    size_t       message_len;
} ngx_noz_alert_view_t;

/*
 * Encode one alert record (without trailing newline) into `out`.
 * Returns NGX_NOZ_OK and the written length through *out_len, or
 * NGX_NOZ_ERROR on NULL arguments, bad level, or insufficient capacity.
 */
ngx_noz_int_t ngx_noz_alert_encode(uint32_t generation, uint64_t unix_sec,
    const char *level, const char *message, char *out, size_t cap,
    size_t *out_len);

/*
 * Verify and decode a NUL-terminated record line. On success `out` holds
 * pointers into `line` (no allocation); returns NGX_NOZ_ERROR on malformed
 * framing or CRC mismatch.
 */
ngx_noz_int_t ngx_noz_alert_decode(const char *line, size_t len,
    ngx_noz_alert_view_t *out);

#ifdef __cplusplus
}
#endif

#endif /* NGX_NOZ_ALERT_H_INCLUDED */

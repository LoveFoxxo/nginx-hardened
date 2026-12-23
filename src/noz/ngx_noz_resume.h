/*
 * nginx-NOZ: established-connection crash dump and resume.
 *
 * A minimal, portable snapshot of an established connection is encoded as
 * explicit little-endian fields followed by a CRC-32 guard. On resume the
 * magic, CRC and monotonic generation are checked first: a tampered,
 * truncated or stale-generation record is rejected before any state is
 * restored.
 */

#ifndef NGX_NOZ_RESUME_H_INCLUDED
#define NGX_NOZ_RESUME_H_INCLUDED

#include "ngx_noz_types.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define NGX_NOZ_RECORD_MAGIC  0x4E4F5A31U  /* "NOZ1" */

typedef struct {
    uint32_t  key;
    uint32_t  generation;
    uint32_t  state;
    uint64_t  rx;
    uint64_t  tx;
} ngx_noz_conn_state_t;

/* Encoded record size: 6 u32/u64 fields + trailing CRC-32. */
#define NGX_NOZ_RECORD_BYTES  36U

/*
 * Encode `in` into `buf` (capacity `cap`). On success the written length is
 * returned through *outlen. Fails on NULL, undersized buffer or bad magic.
 */
ngx_noz_int_t ngx_noz_resume_record(const ngx_noz_conn_state_t *in,
    unsigned char *buf, size_t cap, size_t *outlen);

/*
 * Decode and verify a record. `current_generation` is the live generation:
 * a record whose generation is older is rejected as stale. Returns
 * NGX_NOZ_OK and fills *out on success.
 */
ngx_noz_int_t ngx_noz_resume_restore(const unsigned char *buf, size_t len,
    uint32_t current_generation, ngx_noz_conn_state_t *out);

#ifdef __cplusplus
}
#endif

#endif /* NGX_NOZ_RESUME_H_INCLUDED */

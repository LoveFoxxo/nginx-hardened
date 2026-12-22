/*
 * nginx-NOZ: security hardening wrappers.
 *
 * This layer wraps the GM7 (lifox-lib-security) hardened primitives at the
 * nginx integration boundary: constant-time comparison so a secret compare
 * does not leak through timing, and a checked count x element-size guard so
 * an allocation derived from untrusted input cannot wrap.
 *
 * When GM7 sources are linked, SM3/HMAC seals can be attached at the marked
 * integration points; the fallback here keeps the standalone build
 * dependency-free.
 */

#ifndef NGX_NOZ_SECURITY_H_INCLUDED
#define NGX_NOZ_SECURITY_H_INCLUDED

#include "ngx_noz_types.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Constant-time byte compare. Returns 1 if the buffers are equal over `n`
 * bytes, 0 otherwise. NULL buffers compare equal only when n is 0.
 */
ngx_noz_flag_t ngx_noz_ct_eq(const void *a, const void *b, size_t n);

/*
 * Checked element-count x element-size product. On success writes the byte
 * count through *out; on overflow writes the sentinel and returns error.
 */
ngx_noz_int_t ngx_noz_guard_array(size_t count, size_t elem_size,
    size_t *out);

#ifdef __cplusplus
}
#endif

#endif /* NGX_NOZ_SECURITY_H_INCLUDED */

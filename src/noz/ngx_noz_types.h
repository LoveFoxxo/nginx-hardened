/*
 * nginx-NOZ: minimal standalone type layer.
 *
 * Mirrors the nginx core typedefs/status codes so the NOZ hardening and
 * optimization modules can be compiled and benchmarked without pulling in
 * the full nginx build. When integrated into nginx these map 1:1 onto
 * ngx_core.h declarations.
 */

#ifndef NGX_NOZ_TYPES_H_INCLUDED
#define NGX_NOZ_TYPES_H_INCLUDED

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef intptr_t    ngx_noz_int_t;
typedef uintptr_t   ngx_noz_uint_t;
typedef int         ngx_noz_flag_t;

#define NGX_NOZ_OK       0
#define NGX_NOZ_ERROR   (-1)
#define NGX_NOZ_DECLINED (-2)

#ifndef NGX_NOZ_STATIC
#define NGX_NOZ_STATIC  static
#endif

#ifndef ngx_noz_inline
#define ngx_noz_inline  inline
#endif

#ifdef __cplusplus
}
#endif

#endif /* NGX_NOZ_TYPES_H_INCLUDED */

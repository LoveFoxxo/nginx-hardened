#include "ngx_noz_security.h"
#include "ngx_noz_math.h"

#include <string.h>

ngx_noz_flag_t
ngx_noz_ct_eq(const void *a, const void *b, size_t n)
{
    const unsigned char  *pa = (const unsigned char *) a;
    const unsigned char  *pb = (const unsigned char *) b;
    unsigned              diff = 0;
    size_t                i;

    if (n == 0) {
        return 1;
    }

    if (a == NULL || b == NULL) {
        return 0;
    }

    for (i = 0; i < n; i++) {
        diff |= (unsigned) (pa[i] ^ pb[i]);
    }

    return diff == 0 ? 1 : 0;
}

ngx_noz_int_t
ngx_noz_guard_array(size_t count, size_t elem_size, size_t *out)
{
    if (count == 0 || elem_size == 0) {
        if (out != NULL) {
            *out = 0;
        }
        return NGX_NOZ_OK;
    }

    return ngx_noz_mul_size(count, elem_size, out);
}

/*
 * nginx-NOZ: small self-contained CRC-32 (IEEE 802.3, poly 0xEDB88320).
 * Used to guard serialized connection-resume records against corruption or
 * tampering. Table-free to keep the standalone layer dependency-free.
 */

#ifndef NGX_NOZ_CRC_H_INCLUDED
#define NGX_NOZ_CRC_H_INCLUDED

#include "ngx_noz_types.h"
#include <stddef.h>
#include <stdint.h>

ngx_noz_inline uint32_t
ngx_noz_crc32(const void *data, size_t len)
{
    const unsigned char  *p = (const unsigned char *) data;
    uint32_t             crc = 0xFFFFFFFFU;
    size_t               i;
    unsigned             b;

    for (i = 0; i < len; i++) {
        crc ^= p[i];
        for (b = 0; b < 8; b++) {
            crc = (crc >> 1) ^ (0xEDB88320U & (0U - (crc & 1U)));
        }
    }

    return crc ^ 0xFFFFFFFFU;
}

#endif /* NGX_NOZ_CRC_H_INCLUDED */

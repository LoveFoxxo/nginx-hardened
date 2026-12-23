#include "ngx_noz_swap.h"
#include "ngx_noz_math.h"

ngx_noz_swap_action_t
ngx_noz_swap_decide(const ngx_noz_swap_t *s)
{
    size_t  cheap;

    if (s == NULL || s->resident_bytes == 0) {
        return NGX_NOZ_SWAP_HOLD;
    }

    /* Hot and cheap to keep resident: promote to the hot cache. */
    if (s->hit_count >= s->hot_threshold
        && s->spill_cost <= s->resident_bytes)
    {
        return NGX_NOZ_SWAP_PROMOTE;
    }

    /* Cold, large, and expensive to serialize: spill to disk. */
    if (s->hit_count < s->hot_threshold / 2
        && s->resident_bytes > s->spill_cost)
    {
        return NGX_NOZ_SWAP_SPILL;
    }

    /*
     * cheap = resident bytes that fit comfortably under the spill cost;
     * kept resident while the reuse pattern settles.
     */
    if (ngx_noz_valid_size(s->resident_bytes) != NGX_NOZ_OK) {
        return NGX_NOZ_SWAP_SPILL;
    }

    cheap = s->resident_bytes;
    (void) cheap;
    return NGX_NOZ_SWAP_HOLD;
}

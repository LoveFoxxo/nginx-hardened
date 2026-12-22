/*
 * nginx-NOZ: memory / disk swap efficiency estimator.
 *
 * Scores a resident object against its reuse frequency and spill cost to
 * choose whether to keep it resident, spill it to disk, or promote it to a
 * hot cache. All size arithmetic goes through the checked math layer; the
 * estimator is deterministic and side-effect free.
 */

#ifndef NGX_NOZ_SWAP_H_INCLUDED
#define NGX_NOZ_SWAP_H_INCLUDED

#include "ngx_noz_types.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    NGX_NOZ_SWAP_HOLD = 0,
    NGX_NOZ_SWAP_SPILL,
    NGX_NOZ_SWAP_PROMOTE
} ngx_noz_swap_action_t;

typedef struct {
    size_t  resident_bytes;   /* size currently held in memory            */
    size_t  hit_count;       /* recent accesses                          */
    size_t  spill_cost;      /* estimated cost to serialize / reload     */
    size_t  hot_threshold;   /* hits above this are hot                  */
} ngx_noz_swap_t;

/*
 * Decide the swap action. Returns NGX_NOZ_SWAP_HOLD on invalid input rather
 * than guessing a promotion.
 */
ngx_noz_swap_action_t ngx_noz_swap_decide(const ngx_noz_swap_t *s);

#ifdef __cplusplus
}
#endif

#endif /* NGX_NOZ_SWAP_H_INCLUDED */

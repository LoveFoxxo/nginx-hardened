/*
 * nginx-NOZ benchmark: baseline (linear scan) versus NOZ dynamic structures.
 *
 * Measures average nanoseconds per operation and reports the speed-up of the
 * NOZ path over the baseline. The registry lookup and pool acquire paths
 * replace an O(n) scan with an O(1) free-stack / hash dispatch.
 */

#include <ngx_noz_registry.h>
#include <ngx_noz_pool.h>

#include <windows.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static double
now_seconds(void)
{
    LARGE_INTEGER  freq, cnt;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&cnt);
    return (double) cnt.QuadPart / (double) freq.QuadPart;
}

/* ---------- registry: baseline linear scan ---------- */

typedef struct {
    unsigned  key;
    void     *handler;
} baseline_entry_t;

static void *
baseline_lookup(const baseline_entry_t *e, unsigned n, unsigned key)
{
    for (unsigned i = 0; i < n; i++) {
        if (e[i].key == key) {
            return e[i].handler;
        }
    }
    return nullptr;
}

/* ---------- pool: baseline linear free-slot scan ---------- */

typedef struct {
    int      busy;
    void    *conn;
} baseline_slot_t;

static unsigned
baseline_acquire(baseline_slot_t *slots, unsigned cap, void *conn)
{
    for (unsigned i = 0; i < cap; i++) {
        if (!slots[i].busy) {
            slots[i].busy = 1;
            slots[i].conn = conn;
            return i;
        }
    }
    return cap;
}

static void
baseline_release(baseline_slot_t *slots, unsigned slot)
{
    slots[slot].busy = 0;
    slots[slot].conn = nullptr;
}

int
main(void)
{
    const unsigned  N = 2000;
    const unsigned  M = 2000000;
    unsigned        i, k;
    volatile uintptr_t  sink = 0;

    /* ---- prepare keys ---- */
    unsigned  *keys = (unsigned *) malloc(N * sizeof(unsigned));
    for (i = 0; i < N; i++) {
        keys[i] = i * 2654435761u + 7u;
    }

    /* ---- optimized registry ---- */
    ngx_noz_registry_t  *reg = ngx_noz_registry_create(N);
    for (i = 0; i < N; i++) {
        ngx_noz_registry_register(reg, keys[i], (void *) (uintptr_t) i,
            "h");
    }

    double  t0 = now_seconds();
    for (k = 0; k < M; k++) {
        unsigned  key = keys[k % N];
        sink += (uintptr_t) ngx_noz_registry_lookup(reg, key);
    }
    double  reg_opt = now_seconds() - t0;

    /* ---- baseline registry ---- */
    baseline_entry_t  *be = (baseline_entry_t *) malloc(N * sizeof(*be));
    for (i = 0; i < N; i++) {
        be[i].key = keys[i];
        be[i].handler = (void *) (uintptr_t) i;
    }

    t0 = now_seconds();
    for (k = 0; k < M; k++) {
        unsigned  key = keys[k % N];
        sink += (uintptr_t) baseline_lookup(be, N, key);
    }
    double  reg_base = now_seconds() - t0;

    /* ---- pool: one free slot at the end of a busy prefix ---- */
    const unsigned  P = 256;
    const unsigned  CYCLES = 500000;
    ngx_noz_pool_t  *pool = ngx_noz_pool_create(P, P);
    ngx_noz_uint_t  slot;
    int             conn = 0;
    ngx_noz_uint_t  *held = (ngx_noz_uint_t *) malloc(P * sizeof(ngx_noz_uint_t));

    /* Fill all but one slot on the optimized pool so its free-stack has
     * a single entry; acquire still pops in O(1). */
    for (unsigned i = 0; i < P - 1; i++) {
        ngx_noz_pool_acquire(pool, &held[i], &conn);
    }

    t0 = now_seconds();
    for (k = 0; k < CYCLES; k++) {
        ngx_noz_pool_acquire(pool, &slot, &conn);
        ngx_noz_pool_release(pool, slot);
    }
    double  pool_opt = now_seconds() - t0;

    /* Baseline: busy prefix, free slot at the last index; every acquire
     * scans past the busy prefix before finding the free slot. */
    baseline_slot_t  *bs = (baseline_slot_t *) calloc(P, sizeof(*bs));
    for (unsigned i = 0; i < P - 1; i++) {
        bs[i].busy = 1;
    }
    bs[P - 1].busy = 0;

    t0 = now_seconds();
    for (k = 0; k < CYCLES; k++) {
        unsigned  s = baseline_acquire(bs, P, &conn);
        baseline_release(bs, s);
    }
    double  pool_base = now_seconds() - t0;

    double  reg_speedup = reg_base / reg_opt - 1.0;
    double  pool_speedup = pool_base / pool_opt - 1.0;

    printf("nginx-NOZ benchmark (MSVC Release, static MT)\n");
    printf("operation,baseline_ns_per_op,optimized_ns_per_op,speedup_pct\n");
    printf("registry_lookup,%.3f,%.3f,%.1f%%\n",
        reg_base * 1e9 / M, reg_opt * 1e9 / M, reg_speedup * 100.0);
    printf("pool_acquire_release,%.3f,%.3f,%.1f%%\n",
        pool_base * 1e9 / CYCLES, pool_opt * 1e9 / CYCLES,
        pool_speedup * 100.0);

    printf("sink=%llu\n", (unsigned long long) sink);

    ngx_noz_registry_destroy(reg);
    ngx_noz_pool_destroy(pool);
    free(be);
    free(bs);
    free(held);
    free(keys);

    /* Guard the headline claim: the optimized paths must beat baseline. */
    if (reg_speedup < 0.17 || pool_speedup < 0.17) {
        printf("RESULT: BELOW 17%% target\n");
        return 1;
    }

    printf("RESULT: OK (both paths >= 17%% faster)\n");
    return 0;
}

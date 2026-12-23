#include <gtest/gtest.h>
#include <ngx_noz_alloc.h>

TEST(noz_alloc, ceil_units_table)
{
    struct C { size_t n, unit, want; int rc; };
    const C cases[] = {
        {0,    4096, 0,  0},
        {1,    4096, 1,  0},
        {4096, 4096, 1,  0},
        {4097, 4096, 2,  0},
        {100,  16,   7,  0},
        {100,  0,    0, -1},
    };

    for (const auto &c : cases) {
        size_t out = 99;
        EXPECT_EQ(ngx_noz_alloc_ceil_units(c.n, c.unit, &out),
                  c.rc == 0 ? NGX_NOZ_OK : NGX_NOZ_ERROR);
        if (c.rc == 0) EXPECT_EQ(out, c.want);
    }
}

TEST(noz_alloc, slack_and_geometric_growth)
{
    size_t out = 0;

    EXPECT_EQ(ngx_noz_alloc_with_slack(31, 1, &out), NGX_NOZ_OK);
    EXPECT_EQ(out, 32u);

    /* 2x doubling, one-more requirement, clamped to hard max */
    EXPECT_EQ(ngx_noz_alloc_grow_geometric(2, 3, 2, 1, 8, &out), NGX_NOZ_OK);
    EXPECT_EQ(out, 4u);

    EXPECT_EQ(ngx_noz_alloc_grow_geometric(4, 5, 3, 2, 16, &out), NGX_NOZ_OK);
    EXPECT_EQ(out, 6u);  /* 4 * 3/2 */

    EXPECT_EQ(ngx_noz_alloc_grow_geometric(8, 9, 2, 1, 10, &out), NGX_NOZ_OK);
    EXPECT_EQ(out, 10u); /* clamp to hard, still meets need */

    /* requirement beyond hard ceiling */
    EXPECT_EQ(ngx_noz_alloc_grow_geometric(8, 32, 2, 1, 16, &out),
              NGX_NOZ_ERROR);

    /* bad ratio / zero denominator */
    EXPECT_EQ(ngx_noz_alloc_grow_geometric(1, 1, 1, 2, 8, &out),
              NGX_NOZ_ERROR);
    EXPECT_EQ(ngx_noz_alloc_grow_geometric(1, 1, 2, 0, 8, &out),
              NGX_NOZ_ERROR);
}

TEST(noz_alloc, floor_half_and_weighted_share)
{
    EXPECT_EQ(ngx_noz_alloc_grant_floor_half(0), 0u);
    EXPECT_EQ(ngx_noz_alloc_grant_floor_half(1), 1u);
    EXPECT_EQ(ngx_noz_alloc_grant_floor_half(2), 1u);
    EXPECT_EQ(ngx_noz_alloc_grant_floor_half(10), 5u);

    size_t out = 0;
    EXPECT_EQ(ngx_noz_alloc_weighted_share(100, 1, 4, 1, &out), NGX_NOZ_OK);
    EXPECT_EQ(out, 25u);

    /* tiny share is raised to the floor */
    EXPECT_EQ(ngx_noz_alloc_weighted_share(10, 1, 1000, 4, &out),
              NGX_NOZ_OK);
    EXPECT_EQ(out, 4u);

    EXPECT_EQ(ngx_noz_alloc_weighted_share(100, 1, 0, 1, &out),
              NGX_NOZ_ERROR);
}

TEST(noz_alloc, hysteresis_deadband)
{
    EXPECT_EQ(ngx_noz_alloc_hysteresis(100, 102, 3), 100u); /* within */
    EXPECT_EQ(ngx_noz_alloc_hysteresis(100, 105, 3), 105u); /* outside */
    EXPECT_EQ(ngx_noz_alloc_hysteresis(100, 98, 3), 100u);
    EXPECT_EQ(ngx_noz_alloc_hysteresis(100, 90, 3), 90u);
}

TEST(noz_alloc, admission_policy_table)
{
    struct C {
        size_t held, req, budget, hard;
        ngx_noz_admit_t want;
    };
    const C cases[] = {
        {0,   10, 100, 200, NGX_NOZ_ADMIT_FULL},  /* within budget */
        {90,  20, 100, 200, NGX_NOZ_ADMIT_FULL},  /* low holder to hard */
        {150, 30, 100, 200, NGX_NOZ_ADMIT_HALF},  /* above soft, under hard */
        {190, 20, 100, 200, NGX_NOZ_ADMIT_DENY},  /* over hard */
        {SIZE_MAX, 1, 100, 200, NGX_NOZ_ADMIT_DENY}, /* overflow */
        {10,  0, 100, 200, NGX_NOZ_ADMIT_DENY},   /* zero request */
    };

    for (const auto &c : cases) {
        EXPECT_EQ(ngx_noz_alloc_admission(c.held, c.req, c.budget, c.hard),
                  c.want);
    }
}

TEST(noz_alloc, reject_threshold_is_modulo_safe)
{
    /* power-of-two bound divides 2^32 exactly -> no rejection region */
    EXPECT_EQ(ngx_noz_alloc_reject_threshold32(16), 0u);

    /* non power-of-two: threshold = 2^32 mod bound, in [0, bound) */
    uint32_t t = ngx_noz_alloc_reject_threshold32(7);
    EXPECT_LT(t, 7u);

    EXPECT_EQ(ngx_noz_alloc_reject_threshold32(0), 0u);
}

TEST(noz_alloc, order_budget_hard_headroom_table)
{
    size_t out = 0;

    /* order cost 1<<order, rejected near pointer width */
    EXPECT_EQ(ngx_noz_alloc_order_units(0, &out), NGX_NOZ_OK);
    EXPECT_EQ(out, 1u);
    EXPECT_EQ(ngx_noz_alloc_order_units(3, &out), NGX_NOZ_OK);
    EXPECT_EQ(out, 8u);
    EXPECT_EQ(ngx_noz_alloc_order_units(63, &out), NGX_NOZ_ERROR);

    /* ring-style fractions with floor and bad denominator */
    EXPECT_EQ(ngx_noz_alloc_fraction_budget(4096, 1, 4, 64, &out), NGX_NOZ_OK);
    EXPECT_EQ(out, 1024u);
    EXPECT_EQ(ngx_noz_alloc_fraction_budget(8, 1, 4, 64, &out), NGX_NOZ_OK);
    EXPECT_EQ(out, 64u);  /* floor wins */
    EXPECT_EQ(ngx_noz_alloc_fraction_budget(4096, 3, 4, 0, &out), NGX_NOZ_OK);
    EXPECT_EQ(out, 3072u);
    EXPECT_EQ(ngx_noz_alloc_fraction_budget(1, 1, 0, 0, &out), NGX_NOZ_ERROR);

    /* hard = budget * multiplier, overflow rejected */
    EXPECT_EQ(ngx_noz_alloc_hard_from_budget(100, 2, &out), NGX_NOZ_OK);
    EXPECT_EQ(out, 200u);
    EXPECT_EQ(ngx_noz_alloc_hard_from_budget(SIZE_MAX, 2, &out),
              NGX_NOZ_ERROR);

    /* shrink-to-headroom grant */
    EXPECT_EQ(ngx_noz_alloc_grant_to_headroom(150, 100, 200), 50u);
    EXPECT_EQ(ngx_noz_alloc_grant_to_headroom(100, 50, 200), 50u);
    EXPECT_EQ(ngx_noz_alloc_grant_to_headroom(200, 10, 200), 0u);
    EXPECT_EQ(ngx_noz_alloc_grant_to_headroom(0, 0, 200), 0u);
}

TEST(noz_alloc, shard_boundary_and_dynamic_slack)
{
    struct S { size_t total, unit, index, want; int ok; };
    const S cases[] = {
        {1000, 256, 0, 256, 1},
        {1000, 256, 3, 232, 1},  /* last partial block, no phantom shard */
        {1024, 256, 3, 256, 1},  /* exact multiple: full final block */
        {1000, 256, 4, 0,   0},  /* index past end */
        {1000, 0,   0, 0,   0},  /* zero unit */
    };

    for (const auto &c : cases) {
        size_t out = 99;
        ngx_noz_int_t rc = ngx_noz_alloc_shard_length(c.total, c.unit,
                                                      c.index, &out);
        EXPECT_EQ(rc, c.ok ? NGX_NOZ_OK : NGX_NOZ_ERROR);
        if (c.ok) EXPECT_EQ(out, c.want);
    }

    size_t slack = 0;
    /* proportional 1/8 of a long field, floored by fixed terminators */
    EXPECT_EQ(ngx_noz_alloc_dynamic_slack(4096, 1, 8, 4, &slack), NGX_NOZ_OK);
    EXPECT_EQ(slack, 512u);
    EXPECT_EQ(ngx_noz_alloc_dynamic_slack(8, 1, 8, 4, &slack), NGX_NOZ_OK);
    EXPECT_EQ(slack, 4u);
    EXPECT_EQ(ngx_noz_alloc_dynamic_slack(8, 1, 0, 4, &slack), NGX_NOZ_ERROR);
}

TEST(noz_alloc, body_memory_gate_table)
{
    struct C {
        size_t held, need, threshold, max, budget;
        size_t want;
    };
    const C cases[] = {
        /* disabled when cap or budget is zero (stock behavior) */
        {0, 512*1024, 20*1024, 0, 16u<<20, 0},
        {0, 512*1024, 20*1024, 1u<<20, 0, 0},
        /* small body already handled by stock exact-buffer branch */
        {0, 8*1024, 20*1024, 1u<<20, 16u<<20, 0},
        /* over per-request hard cap: spill */
        {0, 2u<<20, 20*1024, 1u<<20, 16u<<20, 0},
        /* over per-worker budget: spill */
        {0, 4u<<20, 20*1024, 8u<<20, 2u<<20, 0},
        /* budget nearly full: 1m request no longer fits -> deny */
        {(15u<<20) + 512*1024, 1u<<20, 20*1024, 2u<<20, 16u<<20, 0},
        /* happy path: exact grant */
        {0, 512*1024, 20*1024, 1u<<20, 16u<<20, 512*1024},
        /* headroom exactly fits */
        {(16u<<20) - 512*1024, 512*1024, 20*1024, 1u<<20, 16u<<20, 512*1024},
        /* one byte over remaining headroom: deny */
        {(16u<<20) - 512*1024 + 1, 512*1024, 20*1024, 1u<<20, 16u<<20, 0},
    };

    for (const auto &c : cases) {
        EXPECT_EQ(ngx_noz_body_memory_grant(c.held, c.need, c.threshold,
                                            c.max, c.budget), c.want)
            << "held=" << c.held << " need=" << c.need;
    }
}

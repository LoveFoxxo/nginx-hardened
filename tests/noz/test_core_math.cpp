/*
 * Tests pinned to the in-tree checked arithmetic used by real nginx call
 * sites (palloc/array/buf and the sticky cookie length accumulation).
 * ngx_math.h is header-only, so these exercise the exact static inlines the
 * nginx target compiles, not a parallel copy.
 */
#include <gtest/gtest.h>

extern "C" {
#include <ngx_math.h>
}

TEST(core_checked_math, add_size_table)
{
    struct Case { size_t a, b; int rc; size_t out; };

    const Case cases[] = {
        {16, 64, 0, 80},
        {0,  0,  0, 0},
        {NGX_MATH_SIZE_SENTINEL - 2, 1, 0, NGX_MATH_SIZE_SENTINEL - 1},
        {NGX_MATH_SIZE_SENTINEL, 1, -1, NGX_MATH_SIZE_SENTINEL},
        {SIZE_MAX, SIZE_MAX, -1, NGX_MATH_SIZE_SENTINEL},
    };

    for (const auto &c : cases) {
        size_t  out = 0;
        EXPECT_EQ(ngx_priv_math_add_size(c.a, c.b, &out), c.rc)
            << c.a << "+" << c.b;
        EXPECT_EQ(out, c.out);
    }
}

TEST(core_checked_math, mul_size_overflow)
{
    size_t  out = 0;

    EXPECT_EQ(ngx_priv_math_mul_size(16, 64, &out), 0);
    EXPECT_EQ(out, 1024u);

    EXPECT_EQ(ngx_priv_math_mul_size(SIZE_MAX, 16, &out), -1);
    EXPECT_EQ(out, NGX_MATH_SIZE_SENTINEL);

    /* zero factor is exact, not an overflow */
    out = 9;
    EXPECT_EQ(ngx_priv_math_mul_size(0, SIZE_MAX, &out), 0);
    EXPECT_EQ(out, 0u);
}

TEST(core_checked_math, align_up_requires_power_of_two)
{
    size_t  out = 0;

    EXPECT_EQ(ngx_priv_math_align_up_size(13, 8, &out), 0);
    EXPECT_EQ(out, 16u);

    EXPECT_EQ(ngx_priv_math_align_up_size(16, 8, &out), 0);
    EXPECT_EQ(out, 16u);

    EXPECT_EQ(ngx_priv_math_align_up_size(13, 6, &out), -1);
    EXPECT_EQ(out, NGX_MATH_SIZE_SENTINEL);

    EXPECT_EQ(ngx_priv_math_align_up_size(SIZE_MAX, 8, &out), -1);
}

/* Mirrors the multi-term cookie length accumulation helper. */
TEST(core_checked_math, acc_chain_matches_exact_total)
{
    size_t  len = 0;

    len = ngx_priv_math_sat_add_size(len, 10);   /* name */
    len = ngx_priv_math_sat_add_size(len, 1);    /* '='  */
    len = ngx_priv_math_sat_add_size(len, 32);   /* sid  */
    len = ngx_priv_math_sat_add_size(len, 1);    /* ';'  */

    EXPECT_EQ(len, 44u);
    EXPECT_LT(len, NGX_MATH_SIZE_SENTINEL);

    /* saturation on runaway accumulation, never wraps small */
    size_t  huge = NGX_MATH_SIZE_SENTINEL - 1;
    huge = ngx_priv_math_acc4_size(huge, 10, 1, 32, 1);
    EXPECT_EQ(huge, NGX_MATH_SIZE_SENTINEL);
}

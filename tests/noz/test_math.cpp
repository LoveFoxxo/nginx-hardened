#include <gtest/gtest.h>
#include <ngx_noz_math.h>

TEST(noz_math, add_overflows_to_sentinel)
{
    size_t  out = 0;
    EXPECT_EQ(ngx_noz_add_size(SIZE_MAX, 1, &out), NGX_NOZ_ERROR);
    EXPECT_EQ(out, NGX_NOZ_SIZE_SENTINEL);
    EXPECT_EQ(ngx_noz_add_size(20, 22, &out), NGX_NOZ_OK);
    EXPECT_EQ(out, 42u);
}

TEST(noz_math, mul_overflows_to_sentinel)
{
    size_t  out = 0;
    EXPECT_EQ(ngx_noz_mul_size(SIZE_MAX, 2, &out), NGX_NOZ_ERROR);
    EXPECT_EQ(out, NGX_NOZ_SIZE_SENTINEL);
    EXPECT_EQ(ngx_noz_mul_size(6, 7, &out), NGX_NOZ_OK);
    EXPECT_EQ(out, 42u);
}

TEST(noz_math, align_up_rounds_to_power_of_two)
{
    size_t  out = 0;
    EXPECT_EQ(ngx_noz_align_up_size(5, 8, &out), NGX_NOZ_OK);
    EXPECT_EQ(out, 8u);
    EXPECT_EQ(ngx_noz_align_up_size(5, 3, &out), NGX_NOZ_ERROR);
    EXPECT_EQ(ngx_noz_align_up_size(5, 0, &out), NGX_NOZ_ERROR);
}

TEST(noz_math, clamp_rejects_inverted_bounds)
{
    size_t  out = 0;
    EXPECT_EQ(ngx_noz_clamp_size(10, 20, 5, &out), NGX_NOZ_ERROR);
    EXPECT_EQ(ngx_noz_clamp_size(3, 5, 20, &out), NGX_NOZ_OK);
    EXPECT_EQ(out, 5u);
}

TEST(noz_math, ema_rejects_negative_sample)
{
    double  out = 0.0;
    EXPECT_EQ(ngx_noz_ema(0.5, 10.0, -1.0, &out), NGX_NOZ_ERROR);
    EXPECT_EQ(ngx_noz_ema(0.5, 10.0, 20.0, &out), NGX_NOZ_OK);
    EXPECT_DOUBLE_EQ(out, 15.0);
}

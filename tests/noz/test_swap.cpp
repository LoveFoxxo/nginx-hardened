#include <gtest/gtest.h>
#include <ngx_noz_swap.h>

TEST(noz_swap, promote_hot_cheap)
{
    ngx_noz_swap_t  s = { 256, 100, 64, 10 };
    EXPECT_EQ(ngx_noz_swap_decide(&s), NGX_NOZ_SWAP_PROMOTE);
}

TEST(noz_swap, spill_cold_large)
{
    ngx_noz_swap_t  s = { 4096, 1, 1024, 10 };
    EXPECT_EQ(ngx_noz_swap_decide(&s), NGX_NOZ_SWAP_SPILL);
}

TEST(noz_swap, hold_warm_object)
{
    ngx_noz_swap_t  s = { 512, 6, 1024, 10 };
    EXPECT_EQ(ngx_noz_swap_decide(&s), NGX_NOZ_SWAP_HOLD);
}

TEST(noz_swap, null_input_holds)
{
    EXPECT_EQ(ngx_noz_swap_decide(nullptr), NGX_NOZ_SWAP_HOLD);
}

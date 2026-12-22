#include <gtest/gtest.h>
#include <ngx_noz_chunk.h>

TEST(noz_chunk, clamps_to_max_and_floor)
{
    ngx_noz_chunk_t  c;
    ASSERT_EQ(ngx_noz_chunk_init(&c, 256, 4096, 512, 0.5), NGX_NOZ_OK);

    EXPECT_EQ(ngx_noz_chunk_next(&c, 100000), 4096u);

    size_t  v = ngx_noz_chunk_next(&c, 1);
    EXPECT_GE(v, 256u);
    EXPECT_LE(v, 4096u);
}

TEST(noz_chunk, ema_moves_toward_sample)
{
    ngx_noz_chunk_t  c;
    ASSERT_EQ(ngx_noz_chunk_init(&c, 128, 8192, 1024, 0.25), NGX_NOZ_OK);

    size_t  prev = ngx_noz_chunk_next(&c, 2048);
    EXPECT_GT(prev, 1024u);
    EXPECT_LE(prev, 2048u);
}

TEST(noz_chunk, init_rejects_inverted_bounds)
{
    ngx_noz_chunk_t  c;
    EXPECT_EQ(ngx_noz_chunk_init(&c, 1024, 256, 512, 0.5), NGX_NOZ_ERROR);
}

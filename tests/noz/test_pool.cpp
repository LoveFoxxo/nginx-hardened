#include <gtest/gtest.h>
#include <ngx_noz_pool.h>

TEST(noz_pool, acquire_release_roundtrip)
{
    ngx_noz_pool_t  *p = ngx_noz_pool_create(4, 16);
    ASSERT_NE(p, nullptr);

    ngx_noz_uint_t  slot;
    int             conn = 1;

    EXPECT_EQ(ngx_noz_pool_acquire(p, &slot, &conn), NGX_NOZ_OK);
    EXPECT_EQ(ngx_noz_pool_busy(p), 1u);
    EXPECT_EQ(ngx_noz_pool_release(p, slot), NGX_NOZ_OK);
    EXPECT_EQ(ngx_noz_pool_busy(p), 0u);

    ngx_noz_pool_destroy(p);
}

TEST(noz_pool, grows_beyond_initial_capacity)
{
    ngx_noz_pool_t  *p = ngx_noz_pool_create(2, 8);
    ASSERT_NE(p, nullptr);

    ngx_noz_uint_t  s0, s1, s2;
    int             c0 = 0, c1 = 1, c2 = 2;

    ASSERT_EQ(ngx_noz_pool_acquire(p, &s0, &c0), NGX_NOZ_OK);
    ASSERT_EQ(ngx_noz_pool_acquire(p, &s1, &c1), NGX_NOZ_OK);
    ASSERT_EQ(ngx_noz_pool_acquire(p, &s2, &c2), NGX_NOZ_OK);
    EXPECT_EQ(ngx_noz_pool_capacity(p), 4u);
    EXPECT_EQ(ngx_noz_pool_busy(p), 3u);

    ngx_noz_pool_destroy(p);
}

TEST(noz_pool, admit_under_watermark)
{
    ngx_noz_pool_t  *p = ngx_noz_pool_create(4, 10);
    ASSERT_NE(p, nullptr);

    ngx_noz_uint_t  s;
    int             c = 0;
    for (int i = 0; i < 4; i++) {
        ASSERT_EQ(ngx_noz_pool_acquire(p, &s, &c), NGX_NOZ_OK);
    }

    EXPECT_EQ(ngx_noz_pool_admit(p, 2), NGX_NOZ_OK);
    ngx_noz_pool_destroy(p);
}

TEST(noz_pool, decline_over_watermark)
{
    ngx_noz_pool_t  *p = ngx_noz_pool_create(4, 10);
    ASSERT_NE(p, nullptr);

    ngx_noz_uint_t  s;
    int             c = 0;
    for (int i = 0; i < 8; i++) {
        ASSERT_EQ(ngx_noz_pool_acquire(p, &s, &c), NGX_NOZ_OK);
    }

    EXPECT_EQ(ngx_noz_pool_admit(p, 3), NGX_NOZ_DECLINED);
    ngx_noz_pool_destroy(p);
}

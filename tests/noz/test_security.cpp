#include <gtest/gtest.h>
#include <ngx_noz_security.h>
#include <ngx_noz_math.h>

TEST(noz_security, ct_eq_equal_and_different)
{
    const char  a[] = "secret-value";
    const char  b[] = "secret-value";
    const char  c[] = "secret-valuX";

    EXPECT_EQ(ngx_noz_ct_eq(a, b, sizeof(a) - 1), 1);
    EXPECT_EQ(ngx_noz_ct_eq(a, c, sizeof(a) - 1), 0);
    EXPECT_EQ(ngx_noz_ct_eq(a, c, 0), 1);
}

TEST(noz_security, guard_array_computes_size)
{
    size_t  out = 0;
    EXPECT_EQ(ngx_noz_guard_array(16, 64, &out), NGX_NOZ_OK);
    EXPECT_EQ(out, 1024u);
}

TEST(noz_security, guard_array_rejects_overflow)
{
    size_t  out = 0;
    EXPECT_EQ(ngx_noz_guard_array(SIZE_MAX, 16, &out), NGX_NOZ_ERROR);
    EXPECT_EQ(out, NGX_NOZ_SIZE_SENTINEL);
}

TEST(noz_security, guard_array_zero_is_zero)
{
    size_t  out = 9;
    EXPECT_EQ(ngx_noz_guard_array(0, 16, &out), NGX_NOZ_OK);
    EXPECT_EQ(out, 0u);
}

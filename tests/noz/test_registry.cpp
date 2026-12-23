#include <gtest/gtest.h>
#include <ngx_noz_registry.h>

namespace {
int  handler_a;
int  handler_b;
}

TEST(noz_registry, register_and_lookup_hit)
{
    ngx_noz_registry_t  *r = ngx_noz_registry_create(8);
    ASSERT_NE(r, nullptr);

    EXPECT_EQ(ngx_noz_registry_register(r, 7, &handler_a, "alpha"),
        NGX_NOZ_OK);
    EXPECT_EQ(ngx_noz_registry_lookup(r, 7), &handler_a);
    EXPECT_STREQ(ngx_noz_registry_name(r, 7), "alpha");

    ngx_noz_registry_destroy(r);
}

TEST(noz_registry, missing_key_returns_null)
{
    ngx_noz_registry_t  *r = ngx_noz_registry_create(8);
    ASSERT_NE(r, nullptr);

    EXPECT_EQ(ngx_noz_registry_register(r, 1, &handler_a, "a"), NGX_NOZ_OK);
    EXPECT_EQ(ngx_noz_registry_lookup(r, 999), nullptr);
    EXPECT_EQ(ngx_noz_registry_name(r, 999), nullptr);

    ngx_noz_registry_destroy(r);
}

TEST(noz_registry, upsert_replaces_handler)
{
    ngx_noz_registry_t  *r = ngx_noz_registry_create(8);
    ASSERT_NE(r, nullptr);

    ASSERT_EQ(ngx_noz_registry_register(r, 3, &handler_a, "first"),
        NGX_NOZ_OK);
    ASSERT_EQ(ngx_noz_registry_register(r, 3, &handler_b, "second"),
        NGX_NOZ_OK);
    EXPECT_EQ(ngx_noz_registry_lookup(r, 3), &handler_b);
    EXPECT_STREQ(ngx_noz_registry_name(r, 3), "second");
    EXPECT_EQ(ngx_noz_registry_count(r), 1u);

    ngx_noz_registry_destroy(r);
}

TEST(noz_registry, count_grows_with_entries)
{
    ngx_noz_registry_t  *r = ngx_noz_registry_create(4);
    ASSERT_NE(r, nullptr);

    for (unsigned k = 0; k < 20; k++) {
        ASSERT_EQ(ngx_noz_registry_register(r, k, &handler_a, "h"),
            NGX_NOZ_OK);
    }
    EXPECT_EQ(ngx_noz_registry_count(r), 20u);

    ngx_noz_registry_destroy(r);
}

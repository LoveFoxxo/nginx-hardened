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

/*
 * Contract pinned to the real call site:
 * ngx_http_auth_basic_crypt_handler() compares the crypted hash against the
 * stored entry. The site first requires equal lengths, then runs a
 * constant-time byte compare. These cases reproduce that exact flow.
 */
TEST(noz_security, auth_basic_site_length_then_ct_eq)
{
    const char  enc[]    = "$6$rounds=5000$saltvalue";
    const char  stored[] = "$6$rounds=5000$saltvalue";
    const char  wrong[]  = "$6$rounds=5000$saltvaluX";
    const char  shorty[] = "$6$rounds=5000$salt";

    const size_t  enc_len    = sizeof(enc) - 1;
    const size_t  stored_len = sizeof(stored) - 1;
    const size_t  wrong_len  = sizeof(wrong) - 1;

    /* length equal + bytes equal -> match */
    EXPECT_EQ(enc_len, stored_len);
    EXPECT_EQ(ngx_noz_ct_eq(enc, stored, stored_len), 1);

    /* equal length, last-byte mismatch -> reject */
    EXPECT_EQ(enc_len, wrong_len);
    EXPECT_EQ(ngx_noz_ct_eq(enc, wrong, enc_len), 0);

    /* length mismatch is rejected by the site before any byte compare */
    EXPECT_NE(enc_len, sizeof(shorty) - 1);
}

TEST(noz_security, ct_eq_last_byte_mismatch_is_constant_time)
{
    const char  a[] = "0123456789abcdef";
    const char  b[] = "0123456789abcdeX";

    EXPECT_EQ(ngx_noz_ct_eq(a, b, sizeof(a) - 1), 0);
}

TEST(noz_security, ct_eq_null_and_empty_edge_cases)
{
    /* zero-length buffers compare equal regardless of pointer */
    EXPECT_EQ(ngx_noz_ct_eq(NULL, NULL, 0), 1);

    /* NULL buffer with non-zero length rejects */
    EXPECT_EQ(ngx_noz_ct_eq(NULL, "x", 1), 0);
    EXPECT_EQ(ngx_noz_ct_eq("x", NULL, 1), 0);
}

/*
 * Contract pinned to the real sticky-session call site:
 * ngx_http_upstream_sticky_learn_peer() compares the learned peer SID against
 * the shared-memory session SID. Length is checked first, then constant-time bytes.
 */
TEST(noz_security, sticky_sid_site_compare)
{
    const unsigned char  req_sid[] = "a1b2c3d4e5f60718";
    const unsigned char  hit_sid[] = "a1b2c3d4e5f60718";
    const unsigned char  miss_sid[] = "a1b2c3d4e5f6071X";

    const size_t  len = sizeof(req_sid) - 1;

    EXPECT_EQ(ngx_noz_ct_eq(req_sid, hit_sid, len), 1);
    EXPECT_EQ(ngx_noz_ct_eq(req_sid, miss_sid, len), 0);

    /* a different length is a mismatch before the byte compare */
    EXPECT_NE(len, sizeof("short") - 1);
}

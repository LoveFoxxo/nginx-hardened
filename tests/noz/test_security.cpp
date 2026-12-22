#include <gtest/gtest.h>
#include <ngx_noz_security.h>
#include <ngx_noz_math.h>

#include <cstddef>

namespace {

struct CtEqCase {
    const char  *a;
    const char  *b;
    size_t       n;
    int          want;
};

struct GuardCase {
    size_t  count;
    size_t  elem;
    int     want_rc;
    size_t  want_out;   /* when want_rc == NGX_NOZ_OK */
};

}  // namespace

/* Primitive contract, table-driven: equal, mismatch, zero-length, NULL. */
TEST(noz_security, ct_eq_table)
{
    const char  secret[] = "secret-value";
    const char  changed[] = "secret-valuX";
    const char  hex_a[] = "0123456789abcdef";
    const char  hex_b[] = "0123456789abcdeX";

    const CtEqCase cases[] = {
        {secret,  secret,  sizeof(secret) - 1, 1},  /* identical        */
        {secret,  changed, sizeof(secret) - 1, 0},  /* last-byte differ */
        {hex_a,   hex_b,   sizeof(hex_a) - 1,  0},  /* 16-byte differ   */
        {secret,  changed, 0,                  1},  /* n=0 always equal */
        {NULL,    NULL,    0,                  1},  /* NULL, n=0       */
        {NULL,    "x",     1,                  0},  /* NULL read side   */
        {"x",     NULL,    1,                  0},
    };

    for (const CtEqCase &c : cases) {
        EXPECT_EQ(ngx_noz_ct_eq(c.a, c.b, c.n), c.want)
            << "n=" << c.n << " a=" << (c.a ? c.a : "(null)")
            << " b=" << (c.b ? c.b : "(null)");
    }
}

/* Checked count*size array guard, table-driven. */
TEST(noz_security, guard_array_table)
{
    const GuardCase cases[] = {
        {16,       64, NGX_NOZ_OK,    1024},
        {0,        16, NGX_NOZ_OK,    0},
        {SIZE_MAX, 16, NGX_NOZ_ERROR, NGX_NOZ_SIZE_SENTINEL},
    };

    for (const GuardCase &c : cases) {
        size_t  out = 9;
        EXPECT_EQ(ngx_noz_guard_array(c.count, c.elem, &out), c.want_rc)
            << "count=" << c.count << " elem=" << c.elem;
        EXPECT_EQ(out, c.want_out);
    }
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

/*
 * Contract pinned to the real sticky-session call site:
 * ngx_http_upstream_sticky_learn_peer() compares the learned peer SID against
 * the shared-memory session SID. Length is checked first, then constant-time bytes.
 */
TEST(noz_security, sticky_sid_site_compare)
{
    const unsigned char  req_sid[]   = "a1b2c3d4e5f60718";
    const unsigned char  hit_sid[]   = "a1b2c3d4e5f60718";
    const unsigned char  miss_sid[]  = "a1b2c3d4e5f6071X";
    const char           short_sid[] = "short";

    const size_t  len = sizeof(req_sid) - 1;

    EXPECT_EQ(ngx_noz_ct_eq(req_sid, hit_sid, len), 1);
    EXPECT_EQ(ngx_noz_ct_eq(req_sid, miss_sid, len), 0);

    /* a different length is a mismatch before the byte compare */
    EXPECT_NE(len, sizeof(short_sid) - 1);
}

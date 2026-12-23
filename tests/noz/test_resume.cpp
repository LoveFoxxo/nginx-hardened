#include <gtest/gtest.h>
#include <ngx_noz_resume.h>

TEST(noz_resume, roundtrip_restores_state)
{
    ngx_noz_conn_state_t  in = { 42, 3, 5, 1024, 2048 };
    unsigned char         buf[NGX_NOZ_RECORD_BYTES];
    size_t                len = 0;
    ngx_noz_conn_state_t  out;

    ASSERT_EQ(ngx_noz_resume_record(&in, buf, sizeof(buf), &len),
        NGX_NOZ_OK);
    EXPECT_EQ(len, NGX_NOZ_RECORD_BYTES);

    ASSERT_EQ(ngx_noz_resume_restore(buf, len, 3, &out), NGX_NOZ_OK);
    EXPECT_EQ(out.key, 42u);
    EXPECT_EQ(out.generation, 3u);
    EXPECT_EQ(out.state, 5u);
    EXPECT_EQ(out.rx, 1024u);
    EXPECT_EQ(out.tx, 2048u);
}

TEST(noz_resume, tampered_record_rejected)
{
    ngx_noz_conn_state_t  in = { 7, 1, 0, 100, 200 };
    unsigned char         buf[NGX_NOZ_RECORD_BYTES];
    size_t                len = 0;
    ngx_noz_conn_state_t  out;

    ASSERT_EQ(ngx_noz_resume_record(&in, buf, sizeof(buf), &len),
        NGX_NOZ_OK);
    buf[20] ^= 0xff;  /* corrupt a payload byte */

    EXPECT_EQ(ngx_noz_resume_restore(buf, len, 1, &out), NGX_NOZ_ERROR);
}

TEST(noz_resume, stale_generation_rejected)
{
    ngx_noz_conn_state_t  in = { 7, 2, 0, 100, 200 };
    unsigned char         buf[NGX_NOZ_RECORD_BYTES];
    size_t                len = 0;
    ngx_noz_conn_state_t  out;

    ASSERT_EQ(ngx_noz_resume_record(&in, buf, sizeof(buf), &len),
        NGX_NOZ_OK);

    /* Live generation is newer than the snapshot. */
    EXPECT_EQ(ngx_noz_resume_restore(buf, len, 5, &out), NGX_NOZ_DECLINED);
}

TEST(noz_resume, truncated_record_rejected)
{
    ngx_noz_conn_state_t  out;
    unsigned char         buf[NGX_NOZ_RECORD_BYTES];
    EXPECT_EQ(ngx_noz_resume_restore(buf, NGX_NOZ_RECORD_BYTES - 1, 1, &out),
        NGX_NOZ_ERROR);
}

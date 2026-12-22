#include <gtest/gtest.h>
#include <ngx_noz_alert.h>

#include <cstring>
#include <string>

TEST(noz_alert, encode_decode_roundtrip)
{
    char                 buf[NGX_NOZ_ALERT_LINE_MAX + 1];
    size_t               len = 0;
    ngx_noz_alert_view_t v{};

    ASSERT_EQ(ngx_noz_alert_encode(7, 1700000000ULL, "crit",
                                   "worker exited on signal",
                                   buf, sizeof(buf) - 1, &len),
              NGX_NOZ_OK);
    buf[len] = '\0';

    ASSERT_EQ(ngx_noz_alert_decode(buf, len, &v), NGX_NOZ_OK);
    EXPECT_EQ(v.generation, 7u);
    EXPECT_EQ(v.unix_sec, 1700000000ULL);
    EXPECT_EQ(std::string(v.level, v.level_len), "crit");
    EXPECT_EQ(std::string(v.message, v.message_len),
              "worker exited on signal");
}

TEST(noz_alert, message_normalization_and_empty)
{
    char                 buf[NGX_NOZ_ALERT_LINE_MAX + 1];
    size_t               len = 0;
    ngx_noz_alert_view_t v{};

    /* embedded '|' survives in the free-form body; CR/LF become '_' */
    ASSERT_EQ(ngx_noz_alert_encode(1, 42, "alert", "a|b\nc\r\nd",
                                   buf, sizeof(buf) - 1, &len),
              NGX_NOZ_OK);
    buf[len] = '\0';
    ASSERT_EQ(ngx_noz_alert_decode(buf, len, &v), NGX_NOZ_OK);
    EXPECT_EQ(std::string(v.message, v.message_len), "a|b_c__d");

    /* empty message is valid */
    len = 0;
    ASSERT_EQ(ngx_noz_alert_encode(0, 0, "info", "",
                                   buf, sizeof(buf) - 1, &len),
              NGX_NOZ_OK);
    buf[len] = '\0';
    ASSERT_EQ(ngx_noz_alert_decode(buf, len, &v), NGX_NOZ_OK);
    EXPECT_EQ(v.message_len, 0u);
}

TEST(noz_alert, decode_rejects_bad_frames)
{
    const char  *bad[] = {
        "not-a-frame",
        "00000000|",
        "",
    };

    /* a valid frame with one payload byte flipped fails CRC */
    char  tampered[NGX_NOZ_ALERT_LINE_MAX + 1];
    size_t len = 0;
    ASSERT_EQ(ngx_noz_alert_encode(1, 42, "err", "disk full",
                                   tampered, sizeof(tampered) - 1, &len),
              NGX_NOZ_OK);
    tampered[len] = '\0';
    tampered[20] = (tampered[20] == 'X') ? 'Y' : 'X';

    ngx_noz_alert_view_t v{};
    for (const char *f : bad) {
        EXPECT_EQ(ngx_noz_alert_decode(f, strlen(f), &v), NGX_NOZ_ERROR) << f;
    }
    EXPECT_EQ(ngx_noz_alert_decode(tampered, len, &v), NGX_NOZ_ERROR);
}

TEST(noz_alert, encode_rejects_bad_arguments)
{
    char    buf[64];
    size_t  len = 0;

    EXPECT_EQ(ngx_noz_alert_encode(1, 1, NULL, "m", buf, sizeof(buf), &len),
              NGX_NOZ_ERROR);
    EXPECT_EQ(ngx_noz_alert_encode(1, 1, "", "m", buf, sizeof(buf), &len),
              NGX_NOZ_ERROR);
    EXPECT_EQ(ngx_noz_alert_encode(1, 1, "l", "m", NULL, 64, &len),
              NGX_NOZ_ERROR);
    EXPECT_EQ(ngx_noz_alert_encode(1, 1, "l", "m", buf, 4, &len),
              NGX_NOZ_ERROR);
}

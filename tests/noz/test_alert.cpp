#include <gtest/gtest.h>
#include <ngx_noz_alert.h>

#include <cstring>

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

TEST(noz_alert, message_keeps_delimiter_and_normalizes_newline)
{
    char                 buf[NGX_NOZ_ALERT_LINE_MAX + 1];
    size_t               len = 0;
    ngx_noz_alert_view_t v{};

    ASSERT_EQ(ngx_noz_alert_encode(1, 42, "alert",
                                   "a|b\nc\r\nd",
                                   buf, sizeof(buf) - 1, &len),
              NGX_NOZ_OK);
    buf[len] = '\0';

    ASSERT_EQ(ngx_noz_alert_decode(buf, len, &v), NGX_NOZ_OK);
    /* embedded '|' survives inside the free-form message */
    EXPECT_EQ(std::string(v.message, v.message_len), "a|b_c__d");
}

TEST(noz_alert, empty_message_is_valid)
{
    char                 buf[128];
    size_t               len = 0;
    ngx_noz_alert_view_t v{};

    ASSERT_EQ(ngx_noz_alert_encode(0, 0, "info", "",
                                   buf, sizeof(buf) - 1, &len),
              NGX_NOZ_OK);
    buf[len] = '\0';

    ASSERT_EQ(ngx_noz_alert_decode(buf, len, &v), NGX_NOZ_OK);
    EXPECT_EQ(v.message_len, 0u);
}

TEST(noz_alert, crc_tamper_rejected)
{
    char         buf[NGX_NOZ_ALERT_LINE_MAX + 1];
    size_t       len = 0;

    ASSERT_EQ(ngx_noz_alert_encode(1, 42, "err", "disk full",
                                   buf, sizeof(buf) - 1, &len),
              NGX_NOZ_OK);
    buf[len] = '\0';

    /* flip a payload byte past the CRC prefix */
    buf[20] = (buf[20] == 'X') ? 'Y' : 'X';

    ngx_noz_alert_view_t v{};
    EXPECT_EQ(ngx_noz_alert_decode(buf, len, &v), NGX_NOZ_ERROR);
}

TEST(noz_alert, malformed_framing_rejected)
{
    ngx_noz_alert_view_t v{};

    EXPECT_EQ(ngx_noz_alert_decode("not-a-frame", 11, &v), NGX_NOZ_ERROR);
    EXPECT_EQ(ngx_noz_alert_decode("00000000|", 9, &v), NGX_NOZ_ERROR);
    EXPECT_EQ(ngx_noz_alert_decode("", 0, &v), NGX_NOZ_ERROR);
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

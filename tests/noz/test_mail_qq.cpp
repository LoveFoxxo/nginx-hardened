#include <gtest/gtest.h>
#include <ngx_mail_qq.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

TEST(noz_mail_qq, load_reads_env_authcode)
{
    ngx_mail_qq_config_t  cfg;
    putenv("NGINX_NOZ_MAIL_AUTHCODE=env-auth-123");

    EXPECT_EQ(ngx_mail_qq_config_load(&cfg, "fairy@qq.com", nullptr),
        NGX_MAIL_QQ_OK);
    EXPECT_STREQ(cfg.account, "fairy@qq.com");
    EXPECT_STREQ(cfg.auth_code, "env-auth-123");
    EXPECT_EQ(cfg.smtp_port, 465u);
}

TEST(noz_mail_qq, renders_smtp_endpoint)
{
    ngx_mail_qq_config_t  cfg;
    char                   buf[128];
    putenv("NGINX_NOZ_MAIL_AUTHCODE=env-auth-123");

    ASSERT_EQ(ngx_mail_qq_config_load(&cfg, "fairy@foxmail.com", nullptr),
        NGX_MAIL_QQ_OK);
    EXPECT_EQ(ngx_mail_qq_smtp_endpoint(&cfg, buf, sizeof(buf)),
        NGX_MAIL_QQ_OK);
    EXPECT_STREQ(buf, "smtp.qq.com:465");
}

TEST(noz_mail_qq, writes_one_shot_local_record)
{
    const char  *tmp = getenv("TEMP");
    char         path[512];
    size_t       len = 0;

    ASSERT_NE(tmp, nullptr);
    EXPECT_EQ(ngx_mail_qq_local_service_record(tmp, "test", 8099,
                  path, sizeof(path), &len), NGX_MAIL_QQ_OK);

    FILE  *f = fopen(path, "r");
    ASSERT_NE(f, nullptr);
    char  line[160] = {0};
    ASSERT_NE(fgets(line, sizeof(line), f), nullptr);
    fclose(f);

    EXPECT_STREQ(line, "http://127.0.0.1:8099/\r\n");
    remove(path);
}

TEST(noz_mail_qq, alert_envelope_disabled_by_default)
{
    ngx_mail_qq_config_t  cfg;
    char                   buf[256];
    size_t                 len = 0;
    putenv("NGINX_NOZ_MAIL_AUTHCODE=env-auth-123");

    ASSERT_EQ(ngx_mail_qq_config_load(&cfg, "fairy@qq.com", nullptr),
        NGX_MAIL_QQ_OK);
    EXPECT_EQ(ngx_mail_qq_alert_envelope(&cfg, "error", "boom",
                  buf, sizeof(buf), &len), NGX_MAIL_QQ_ERROR);

    cfg.alerts_enabled = 1;
    EXPECT_EQ(ngx_mail_qq_alert_envelope(&cfg, "error", "boom",
                  buf, sizeof(buf), &len), NGX_MAIL_QQ_OK);
    EXPECT_NE(strstr(buf, "fairy@qq.com"), nullptr);
    EXPECT_NE(strstr(buf, "boom"), nullptr);
}

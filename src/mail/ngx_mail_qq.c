#include "ngx_mail_qq.h"
#include "../noz/ngx_noz_math.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void
ngx_mail_qq_trim(char *s)
{
    char  *p;

    if (s == NULL) {
        return;
    }

    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') {
        s++;
    }

    p = s + strlen(s);
    while (p > s && (p[-1] == ' ' || p[-1] == '\t'
                     || p[-1] == '\r' || p[-1] == '\n'))
    {
        *--p = '\0';
    }
}

static int
ngx_mail_qq_read_auth_file(const char *path, char *out, size_t cap)
{
    FILE  *f;

    if (path == NULL || *path == '\0') {
        return 0;
    }

    f = fopen(path, "r");
    if (f == NULL) {
        return 0;
    }

    if (fgets(out, (int) cap, f) == NULL) {
        fclose(f);
        return 0;
    }

    fclose(f);
    ngx_mail_qq_trim(out);
    return out[0] != '\0';
}

ngx_noz_int_t
ngx_mail_qq_config_load(ngx_mail_qq_config_t *cfg, const char *account,
    const char *auth_file)
{
    const char  *env;

    if (cfg == NULL || account == NULL || *account == '\0') {
        return NGX_MAIL_QQ_NO_CREDENTIAL;
    }

    memset(cfg, 0, sizeof(*cfg));
    strncpy(cfg->account, account, sizeof(cfg->account) - 1);
    strncpy(cfg->smtp_host, NGX_MAIL_QQ_HOST_DEFAULT,
        sizeof(cfg->smtp_host) - 1);
    cfg->smtp_port = NGX_MAIL_QQ_PORT_DEFAULT;
    cfg->use_ssl = 1;
    cfg->alerts_enabled = 0;

    env = getenv(NGX_MAIL_QQ_AUTH_ENV);
    if (env != NULL && *env != '\0') {
        strncpy(cfg->auth_code, env, sizeof(cfg->auth_code) - 1);
    } else if (!ngx_mail_qq_read_auth_file(auth_file, cfg->auth_code,
                 sizeof(cfg->auth_code)))
    {
        return NGX_MAIL_QQ_NO_CREDENTIAL;
    }

    return NGX_MAIL_QQ_OK;
}

ngx_noz_int_t
ngx_mail_qq_smtp_endpoint(const ngx_mail_qq_config_t *cfg, char *buf,
    size_t cap)
{
    if (cfg == NULL || buf == NULL || cap == 0) {
        return NGX_MAIL_QQ_ERROR;
    }

    snprintf(buf, cap, "%s:%u", cfg->smtp_host, (unsigned) cfg->smtp_port);
    return NGX_MAIL_QQ_OK;
}

ngx_noz_int_t
ngx_mail_qq_local_service_record(const char *work_dir, const char *tag,
    uint16_t local_port, char *buf, size_t cap, size_t *out_len)
{
    FILE  *f;
    char   path[512];
    char   url[160];
    size_t  dir_len, tag_len;

    if (work_dir == NULL || buf == NULL || cap == 0 || out_len == NULL) {
        return NGX_MAIL_QQ_ERROR;
    }

    dir_len = strlen(work_dir);
    tag_len = (tag != NULL) ? strlen(tag) : 0;

    if (dir_len + tag_len + 32 >= sizeof(path)) {
        return NGX_MAIL_QQ_ERROR;
    }

    snprintf(path, sizeof(path), "%s/noz-mail-local-%s.url", work_dir,
        tag != NULL ? tag : "default");
    snprintf(url, sizeof(url), "http://127.0.0.1:%u/\r\n",
        (unsigned) local_port);

    f = fopen(path, "w");
    if (f == NULL) {
        return NGX_MAIL_QQ_ERROR;
    }

    fputs(url, f);
    fclose(f);

    snprintf(buf, cap, "%s", path);
    *out_len = strlen(buf);
    return NGX_MAIL_QQ_OK;
}

ngx_noz_int_t
ngx_mail_qq_alert_envelope(const ngx_mail_qq_config_t *cfg, const char *level,
    const char *message, char *buf, size_t cap, size_t *out_len)
{
    int  n;

    if (cfg == NULL || !cfg->alerts_enabled || message == NULL) {
        return NGX_MAIL_QQ_ERROR;
    }

    n = snprintf(buf, cap,
        "To: %s\r\nSubject: [nginx-NOZ] %s: %s\r\n\r\n%s\r\n",
        cfg->account, level != NULL ? level : "alert", message, message);

    if (n < 0 || (size_t) n >= cap) {
        return NGX_MAIL_QQ_ERROR;
    }

    *out_len = (size_t) n;
    return NGX_MAIL_QQ_OK;
}

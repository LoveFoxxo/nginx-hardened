/*
 * nginx-NOZ: QQ / Foxmail mailbox adapter.
 *
 * QQ mail (and Foxmail aliases) authenticate over SMTP/IMAP/POP3 with a
 * separate SMTP authorization code, not the account password. The code is
 * never compiled in: it is read from the NGINX_NOZ_MAIL_AUTHCODE environment
 * variable, or from a one-time file whose path is supplied at startup.
 *
 * When the mail feature is enabled with no nginx.conf present, the adapter
 * can still bring up a minimal local service: it writes a one-shot record
 * file describing the local service URL, which a lightweight local contact
 * endpoint reads once. Alerts / crash summaries are handed to the optional
 * forward hook only when a mailbox is configured.
 */

#ifndef NGX_MAIL_QQ_H_INCLUDED
#define NGX_MAIL_QQ_H_INCLUDED

#include "../noz/ngx_noz_types.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define NGX_MAIL_QQ_HOST_DEFAULT   "smtp.qq.com"
#define NGX_MAIL_QQ_PORT_DEFAULT   465U
#define NGX_MAIL_QQ_AUTH_ENV       "NGINX_NOZ_MAIL_AUTHCODE"

enum {
    NGX_MAIL_QQ_OK = 0,
    NGX_MAIL_QQ_ERROR = -1,
    NGX_MAIL_QQ_NO_CREDENTIAL = -2
};

typedef struct {
    char      account[256];      /* mailbox address, e.g. user@qq.com     */
    char      auth_code[64];     /* SMTP authorization code (not password) */
    char      smtp_host[128];
    uint16_t  smtp_port;
    int       use_ssl;
    int       alerts_enabled;
} ngx_mail_qq_config_t;

/*
 * Load configuration. `auth_file` may be NULL: the authorization code is then
 * taken from the environment. Returns NGX_MAIL_QQ_NO_CREDENTIAL when no
 * account / code could be resolved.
 */
ngx_noz_int_t ngx_mail_qq_config_load(ngx_mail_qq_config_t *cfg,
    const char *account, const char *auth_file);

/* Render the SMTP endpoint (host:port) into buf. Returns NGX_MAIL_QQ_OK. */
ngx_noz_int_t ngx_mail_qq_smtp_endpoint(const ngx_mail_qq_config_t *cfg,
    char *buf, size_t cap);

/*
 * Write the one-shot local service record: a file named
 * `noz-mail-local-<tag>.url` under `work_dir`, holding the local service
 * URL. Returns NGX_MAIL_QQ_OK and the record path through *out_path_len.
 */
ngx_noz_int_t ngx_mail_qq_local_service_record(const char *work_dir,
    const char *tag, uint16_t local_port, char *buf, size_t cap,
    size_t *out_len);

/*
 * Build an alert message envelope (subject + body) for forwarding to the
 * configured mailbox. Returns NGX_MAIL_QQ_ERROR when alerts are disabled.
 */
ngx_noz_int_t ngx_mail_qq_alert_envelope(const ngx_mail_qq_config_t *cfg,
    const char *level, const char *message, char *buf, size_t cap,
    size_t *out_len);

#ifdef __cplusplus
}
#endif

#endif /* NGX_MAIL_QQ_H_INCLUDED */

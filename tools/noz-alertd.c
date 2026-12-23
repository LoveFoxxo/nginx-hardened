/*
 * noz-alertd: local alert spool command line (nginx-NOZ sidecar, layer 1).
 *
 *   noz-alertd record --spool FILE --level LEVEL --msg TEXT [--gen N]
 *   noz-alertd list   --spool FILE
 *
 * `record` appends one CRC-framed alert line; `list` verifies and prints the
 * spool, reporting corrupted records instead of aborting. The SMTP/TLS drain
 * and the in-nginx fatal hook are separate layers over the same file format.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "ngx_noz_alert.h"

static const char *
arg_value(int argc, char **argv, const char *key, const char *def)
{
    int  i;
    size_t  klen = strlen(key);

    for (i = 2; i + 1 < argc; i++) {
        if (strcmp(argv[i], key) == 0) {
            return argv[i + 1];
        }

        if (strncmp(argv[i], key, klen) == 0 && argv[i][klen] == '=') {
            return argv[i] + klen + 1;
        }
    }

    return def;
}

static int
cmd_record(int argc, char **argv)
{
    const char  *spool = arg_value(argc, argv, "--spool", NULL);
    const char  *level = arg_value(argc, argv, "--level", "alert");
    const char  *msg   = arg_value(argc, argv, "--msg", "");
    const char  *gen_s = arg_value(argc, argv, "--gen", "0");
    char         line[NGX_NOZ_ALERT_LINE_MAX + 1];
    size_t       len = 0;
    uint32_t     gen = (uint32_t) strtoul(gen_s, NULL, 10);
    FILE        *fp;

    if (spool == NULL) {
        fprintf(stderr, "record: --spool is required\n");
        return 2;
    }

    if (ngx_noz_alert_encode(gen, (uint64_t) time(NULL), level, msg,
                             line, sizeof(line) - 1, &len) != NGX_NOZ_OK)
    {
        fprintf(stderr, "record: encode failed\n");
        return 1;
    }

    line[len] = '\0';

    fp = fopen(spool, "ab");
    if (fp == NULL) {
        fprintf(stderr, "record: cannot open spool: %s\n", spool);
        return 1;
    }

    if (fwrite(line, 1, len, fp) != len || fputc('\n', fp) == EOF) {
        fprintf(stderr, "record: short write to spool\n");
        fclose(fp);
        return 1;
    }

    if (fclose(fp) != 0) {
        fprintf(stderr, "record: close failed\n");
        return 1;
    }

    printf("appended %u bytes to %s\n", (unsigned) len, spool);
    return 0;
}

static int
cmd_list(int argc, char **argv)
{
    const char  *spool = arg_value(argc, argv, "--spool", NULL);
    FILE        *fp;
    char         line[NGX_NOZ_ALERT_LINE_MAX + 2];
    unsigned long long  lineno = 0;
    unsigned long long  bad = 0;

    if (spool == NULL) {
        fprintf(stderr, "list: --spool is required\n");
        return 2;
    }

    fp = fopen(spool, "rb");
    if (fp == NULL) {
        fprintf(stderr, "list: cannot open spool: %s\n", spool);
        return 1;
    }

    while (fgets(line, (int) sizeof(line), fp) != NULL) {
        size_t                    len;
        ngx_noz_alert_view_t      v;

        lineno++;
        len = strlen(line);

        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
            line[--len] = '\0';
        }

        if (len == 0) {
            continue;
        }

        if (ngx_noz_alert_decode(line, len, &v) != NGX_NOZ_OK) {
            bad++;
            printf("#%llu CORRUPT %.*s\n", lineno,
                   (int) (len > 80 ? 80 : len), line);
            continue;
        }

        printf("#%llu gen=%u t=%llu [%.*s] %.*s\n", lineno,
               v.generation, (unsigned long long) v.unix_sec,
               (int) v.level_len, v.level,
               (int) v.message_len, v.message);
    }

    fclose(fp);

    if (bad) {
        fprintf(stderr, "%llu corrupt record(s) skipped\n", bad);
        return 1;
    }

    return 0;
}

int
main(int argc, char **argv)
{
    if (argc >= 2 && strcmp(argv[1], "record") == 0) {
        return cmd_record(argc, argv);
    }

    if (argc >= 2 && strcmp(argv[1], "list") == 0) {
        return cmd_list(argc, argv);
    }

    fprintf(stderr,
            "usage:\n"
            "  noz-alertd record --spool FILE --level LVL --msg TEXT [--gen N]\n"
            "  noz-alertd list   --spool FILE\n");
    return 2;
}

/* WAND - one https question (see net.h). Mbed TLS is built in, so it doesn't depend on what the Brick has */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "net.h"
#include "version.h"
#ifndef WITH_TLS
int net_get(const char *host, const char *path, char *body, int size, int *status, char *moved, int msize, char *why, int wsize)
{
    (void)host; (void)path; (void)body; (void)size; (void)status; (void)moved; (void)msize;
    snprintf(why, (size_t)wsize, "no internet in this build");
    return 0;
}
#else
#include <strings.h>
#include <mbedtls/ctr_drbg.h>
#include <mbedtls/entropy.h>
#include <mbedtls/error.h>
#include <mbedtls/net_sockets.h>
#include <mbedtls/ssl.h>
#include <mbedtls/x509_crt.h>
#include "log.h"

#define CERTS "certs.pem"
int net_get(const char *host, const char *path, char *body, int size, int *status, char *moved, int msize, char *why, int wsize)
{
    static mbedtls_x509_crt ca;
    static int have_ca;
    mbedtls_net_context net; mbedtls_ssl_context ssl; mbedtls_ssl_config conf; mbedtls_entropy_context ent; mbedtls_ctr_drbg_context rng;
    int ok = 0, r, n = 0;
    char q[900], *all = malloc(65536);
    const char *step = "memory";
    moved[0] = body[0] = 0; *status = 0;
    if (!have_ca) { mbedtls_x509_crt_init(&ca); mbedtls_x509_crt_parse_file(&ca, CERTS); have_ca = 1; }
    mbedtls_net_init(&net); mbedtls_ssl_init(&ssl); mbedtls_ssl_config_init(&conf); mbedtls_entropy_init(&ent); mbedtls_ctr_drbg_init(&rng);
#define TRY(what, call) do { step = what; if ((r = (call)) != 0) goto out; } while (0)
    r = -1;
    if (!all) goto out;
    TRY("no internet", mbedtls_net_connect(&net, host, "443", MBEDTLS_NET_PROTO_TCP));
    TRY("random", mbedtls_ctr_drbg_seed(&rng, mbedtls_entropy_func, &ent, NULL, 0));
    TRY("setup", mbedtls_ssl_config_defaults(&conf, MBEDTLS_SSL_IS_CLIENT, MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT));
    mbedtls_ssl_conf_authmode(&conf, MBEDTLS_SSL_VERIFY_OPTIONAL);       /* checked by hand just below */
    mbedtls_ssl_conf_ca_chain(&conf, &ca, NULL);
    mbedtls_ssl_conf_rng(&conf, mbedtls_ctr_drbg_random, &rng);
    mbedtls_ssl_conf_read_timeout(&conf, 12000);
    TRY("setup", mbedtls_ssl_setup(&ssl, &conf));
    TRY("setup", mbedtls_ssl_set_hostname(&ssl, host));
    mbedtls_ssl_set_bio(&ssl, &net, mbedtls_net_send, NULL, mbedtls_net_recv_timeout);
    TRY("the site didn't answer", mbedtls_ssl_handshake(&ssl));
    /* the right site? A wrong date is forgiven: the Brick's clock is often off */
    TRY("couldn't be sure of the site", (int)(mbedtls_ssl_get_verify_result(&ssl) & ~(uint32_t)(MBEDTLS_X509_BADCERT_EXPIRED | MBEDTLS_X509_BADCERT_FUTURE)));
    n = snprintf(q, sizeof(q), "GET %s HTTP/1.0\r\nHost: %s\r\nUser-Agent: BarcodeVault/" VERSION " (https://github.com/waxfangs/wand)\r\nAccept: application/json\r\nConnection: close\r\n\r\n", path, host);
    step = "sending";
    for (int at = 0; at < n; at += r) if ((r = mbedtls_ssl_write(&ssl, (unsigned char *)q + at, (size_t)(n - at))) <= 0) goto out;
    for (n = 0; n < 65535; n += r) { r = mbedtls_ssl_read(&ssl, (unsigned char *)all + n, (size_t)(65535 - n)); if (r <= 0) break; }
    all[n] = 0;
    step = "the answer was cut short"; r = -1;
    char *b = strstr(all, "\r\n\r\n");
    if (!b || sscanf(all, "HTTP/%*s %d", status) != 1) goto out;
    *b = 0; b += 4;
    for (char *l = strstr(all, "\r\n"); l; l = strstr(l + 2, "\r\n")) if (!strncasecmp(l + 2, "Location:", 9)) { l += 11; l += strspn(l, " "); snprintf(moved, (size_t)msize, "%.*s", (int)strcspn(l, "\r\n"), l); break; }
    snprintf(body, (size_t)size, "%s", b);
    ok = 1;
out:
    if (!ok) { snprintf(why, (size_t)wsize, "%s", step); nlog("%s: %s (%d)", host, step, r); }
    mbedtls_ssl_close_notify(&ssl);
    mbedtls_net_free(&net); mbedtls_ssl_free(&ssl); mbedtls_ssl_config_free(&conf); mbedtls_ctr_drbg_free(&rng); mbedtls_entropy_free(&ent);
    free(all);
    return ok;
}
#endif

#include "tls.h"

#include <stdio.h>

#include <openssl/err.h>

void tls_print_errors(const char *prog, const char *what) {
    unsigned long e = ERR_get_error();
    if (e == 0) {
        fprintf(stderr, "%s: %s failed\n", prog, what);
    }
    for (; e != 0; e = ERR_get_error()) {
        char buf[256];
        ERR_error_string_n(e, buf, sizeof buf);
        fprintf(stderr, "%s: %s: %s\n", prog, what, buf);
    }
}

const char *tls_last_error(char *buf, size_t len) {
    unsigned long e = ERR_get_error();
    if (e == 0) {
        snprintf(buf, len, "connection closed");
    } else {
        const char *reason = ERR_reason_error_string(e);
        snprintf(buf, len, "%s", reason ? reason : "TLS error");
    }
    ERR_clear_error();
    return buf;
}

SSL_CTX *tls_server_ctx(const char *cert, const char *key, const char *client_ca) {
    SSL_CTX *ctx = SSL_CTX_new(TLS_server_method());
    if (ctx == NULL || SSL_CTX_set_min_proto_version(ctx, TLS1_2_VERSION) != 1 ||
        SSL_CTX_use_certificate_chain_file(ctx, cert) != 1 ||
        SSL_CTX_use_PrivateKey_file(ctx, key, SSL_FILETYPE_PEM) != 1 ||
        SSL_CTX_check_private_key(ctx) != 1) {
        tls_print_errors("securechatd", "loading certificate/key");
        SSL_CTX_free(ctx);
        return NULL;
    }
    if (client_ca != NULL) {
        STACK_OF(X509_NAME) *names = SSL_load_client_CA_file(client_ca); /* sent to clients as hints */
        if (SSL_CTX_load_verify_locations(ctx, client_ca, NULL) != 1 || names == NULL) {
            tls_print_errors("securechatd", client_ca);
            SSL_CTX_free(ctx);
            return NULL;
        }
        SSL_CTX_set_client_CA_list(ctx, names);
        SSL_CTX_set_verify(ctx, SSL_VERIFY_PEER | SSL_VERIFY_FAIL_IF_NO_PEER_CERT, NULL);
    }
    /* Non-blocking writes: accept partial writes, and a buffer that moves
     * (realloc) between a WANT_WRITE and the retry. */
    SSL_CTX_set_mode(ctx, SSL_MODE_ENABLE_PARTIAL_WRITE | SSL_MODE_ACCEPT_MOVING_WRITE_BUFFER);
    SSL_CTX_set_options(ctx, SSL_OP_NO_RENEGOTIATION);
    return ctx;
}

SSL_CTX *tls_client_ctx(const char *cafile, const char *cert, const char *key) {
    SSL_CTX *ctx = SSL_CTX_new(TLS_client_method());
    if (ctx == NULL || SSL_CTX_set_min_proto_version(ctx, TLS1_2_VERSION) != 1) {
        tls_print_errors("securechat", "SSL_CTX_new");
        SSL_CTX_free(ctx);
        return NULL;
    }
    SSL_CTX_set_verify(ctx, SSL_VERIFY_PEER, NULL);
    int ok = cafile ? SSL_CTX_load_verify_locations(ctx, cafile, NULL) : SSL_CTX_set_default_verify_paths(ctx);
    if (ok == 1 && cert != NULL) {
        ok = SSL_CTX_use_certificate_chain_file(ctx, cert) == 1 &&
             SSL_CTX_use_PrivateKey_file(ctx, key ? key : cert, SSL_FILETYPE_PEM) == 1 &&
             SSL_CTX_check_private_key(ctx) == 1;
    }
    if (ok != 1) {
        tls_print_errors("securechat", "loading certificates");
        SSL_CTX_free(ctx);
        return NULL;
    }
    SSL_CTX_clear_mode(ctx, SSL_MODE_AUTO_RETRY); /* see exercise 23 */
    return ctx;
}

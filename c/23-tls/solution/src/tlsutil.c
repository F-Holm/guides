#include "tlsutil.h"

#include <stdio.h>

#include <openssl/err.h>

void tls_print_errors(const char *prog, const char *what) {
    unsigned long e = ERR_get_error();
    if (e == 0) {
        fprintf(stderr, "%s: %s failed\n", prog, what);
        return;
    }
    for (; e != 0; e = ERR_get_error()) {
        char buf[256];
        ERR_error_string_n(e, buf, sizeof buf);
        fprintf(stderr, "%s: %s: %s\n", prog, what, buf);
    }
}

void tls_describe(const SSL *ssl, char *out, size_t out_len) {
    snprintf(out, out_len, "%s %s", SSL_get_version(ssl), SSL_get_cipher_name(ssl));
}

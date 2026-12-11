#ifndef TLSUTIL_H
#define TLSUTIL_H

#include <openssl/ssl.h>

/* Prints "prog: what: <OpenSSL error queue>" to stderr and clears the queue. */
void tls_print_errors(const char *prog, const char *what);

/* Prints the negotiated version and cipher, e.g. "TLSv1.3 TLS_AES_256_GCM_SHA384". */
void tls_describe(const SSL *ssl, char *out, size_t out_len);

#endif /* TLSUTIL_H */

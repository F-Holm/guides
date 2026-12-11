#ifndef TLS_H
#define TLS_H

#include <openssl/ssl.h>

/* Server context: TLS >= 1.2, the certificate chain and key loaded and checked.
 * If client_ca is not NULL, clients must present a certificate signed by it. */
SSL_CTX *tls_server_ctx(const char *cert, const char *key, const char *client_ca);

/* Client context: verifies the server against cafile (or the system store),
 * optionally presenting a client certificate. */
SSL_CTX *tls_client_ctx(const char *cafile, const char *cert, const char *key);

/* Prints the OpenSSL error queue as "prog: what: reason" lines, and clears it. */
void tls_print_errors(const char *prog, const char *what);

/* The first queued OpenSSL error as a short string (clears the queue). */
const char *tls_last_error(char *buf, size_t len);

#endif /* TLS_H */

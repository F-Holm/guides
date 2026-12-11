/* securechat: a verifying TLS chat client (exercise 23's tls-client, plus an
 * optional client certificate for servers that require one).
 *   securechat [-C CAFILE] [-n NAME] [-c CERT -k KEY] <host> <port> */
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <openssl/err.h>
#include <openssl/ssl.h>
#include <openssl/x509v3.h>

#include "net.h"
#include "tls.h"

static int write_all_tls(SSL *ssl, const char *buf, int len) {
    while (len > 0) {
        int n = SSL_write(ssl, buf, len);
        if (n > 0) {
            buf += n;
            len -= n;
            continue;
        }
        int err = SSL_get_error(ssl, n);
        if (err != SSL_ERROR_WANT_READ && err != SSL_ERROR_WANT_WRITE) {
            tls_print_errors("securechat", "SSL_write");
            return -1;
        }
    }
    return 0;
}

/* Reads whatever TLS data is available. 0 = keep going, 1 = clean close, -1 = error. */
static int drain(SSL *ssl) {
    char buf[16384];
    do {
        int n = SSL_read(ssl, buf, sizeof buf);
        if (n > 0) {
            fwrite(buf, 1, (size_t)n, stdout);
            fflush(stdout);
            continue;
        }
        switch (SSL_get_error(ssl, n)) {
        case SSL_ERROR_WANT_READ:
        case SSL_ERROR_WANT_WRITE:
            return 0; /* nothing more for now: back to poll */
        case SSL_ERROR_ZERO_RETURN:
            return 1; /* close_notify: a clean end */
        default:
            tls_print_errors("securechat", "connection ended abnormally");
            return -1;
        }
    } while (SSL_pending(ssl) > 0); /* decrypted bytes still buffered inside OpenSSL */
    return 0;
}

static int relay(SSL *ssl, int fd) {
    int stdin_open = 1;
    for (;;) {
        struct pollfd p[2] = {
            {.fd = fd, .events = POLLIN},
            {.fd = stdin_open ? STDIN_FILENO : -1, .events = POLLIN},
        };
        if (poll(p, 2, -1) < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("poll");
            return -1;
        }
        if (p[0].revents != 0) {
            int rc = drain(ssl);
            if (rc != 0) {
                return rc > 0 ? 0 : -1;
            }
        }
        if (p[1].revents != 0) {
            char buf[4096];
            ssize_t n = read(STDIN_FILENO, buf, sizeof buf);
            if (n > 0) {
                if (write_all_tls(ssl, buf, (int)n) != 0) {
                    return -1;
                }
            } else if (n == 0 || errno != EINTR) {
                SSL_shutdown(ssl); /* send close_notify, keep reading the replies */
                stdin_open = 0;
            }
        }
    }
}

int main(int argc, char *argv[]) {
    const char *cafile = NULL, *name = NULL, *cert = NULL, *key = NULL;
    int i = 1;
    for (; i + 1 < argc && argv[i][0] == '-'; i += 2) {
        if (strcmp(argv[i], "-C") == 0) {
            cafile = argv[i + 1];
        } else if (strcmp(argv[i], "-n") == 0) {
            name = argv[i + 1];
        } else if (strcmp(argv[i], "-c") == 0) {
            cert = argv[i + 1];
        } else if (strcmp(argv[i], "-k") == 0) {
            key = argv[i + 1];
        } else {
            break;
        }
    }
    if (argc - i != 2) {
        fprintf(stderr, "usage: securechat [-C CAFILE] [-n NAME] [-c CERT -k KEY] <host> <port>\n");
        return EXIT_FAILURE;
    }
    const char *host = argv[i];
    const char *port = argv[i + 1];
    if (name == NULL) {
        name = host;
    }
    signal(SIGPIPE, SIG_IGN);

    SSL_CTX *ctx = tls_client_ctx(cafile, cert, key);
    if (ctx == NULL) {
        return EXIT_FAILURE;
    }
    int status = EXIT_FAILURE;
    SSL *ssl = NULL;
    int fd = tcp_connect(host, port);
    if (fd < 0) {
        goto out;
    }
    ssl = SSL_new(ctx);
    if (ssl == NULL || SSL_set_fd(ssl, fd) != 1 || SSL_set_tlsext_host_name(ssl, name) != 1 ||
        SSL_set1_host(ssl, name) != 1) {
        tls_print_errors("securechat", "SSL setup");
        goto out;
    }
    if (SSL_connect(ssl) <= 0) {
        long v = SSL_get_verify_result(ssl);
        if (v != X509_V_OK) {
            fprintf(stderr, "securechat: certificate verification failed: %s\n", X509_verify_cert_error_string(v));
            ERR_clear_error();
        } else {
            tls_print_errors("securechat", "handshake");
        }
        goto out;
    }
    fprintf(stderr, "securechat: connected, %s %s\n", SSL_get_version(ssl), SSL_get_cipher_name(ssl));
    status = relay(ssl, fd) == 0 ? EXIT_SUCCESS : EXIT_FAILURE;

out:
    SSL_free(ssl);
    if (fd >= 0) {
        close(fd);
    }
    SSL_CTX_free(ctx);
    return status;
}

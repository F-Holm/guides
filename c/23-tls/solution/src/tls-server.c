/* A forking TLS echo server. Usage: tls-server [-p PORT] <cert.pem> <key.pem> */
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

#include <openssl/err.h>
#include <openssl/ssl.h>

#include "net.h"
#include "tlsutil.h"

#define PROG "tls-server"

static void reap_children(int sig) {
    (void)sig;
    int saved = errno;
    while (waitpid(-1, NULL, WNOHANG) > 0) {
    }
    errno = saved;
}

static SSL_CTX *make_server_ctx(const char *cert, const char *key) {
    SSL_CTX *ctx = SSL_CTX_new(TLS_server_method());
    if (ctx == NULL) {
        tls_print_errors(PROG, "SSL_CTX_new");
        return NULL;
    }
    if (SSL_CTX_set_min_proto_version(ctx, TLS1_2_VERSION) != 1 ||
        SSL_CTX_use_certificate_chain_file(ctx, cert) != 1 ||
        SSL_CTX_use_PrivateKey_file(ctx, key, SSL_FILETYPE_PEM) != 1 ||
        SSL_CTX_check_private_key(ctx) != 1) { /* the key must match the certificate */
        tls_print_errors(PROG, "loading certificate/key");
        SSL_CTX_free(ctx);
        return NULL;
    }
    return ctx;
}

/* Runs in the child: handshake, then echo until close_notify or EOF. */
static int serve(SSL_CTX *ctx, int fd, const char *peer) {
    SSL *ssl = SSL_new(ctx);
    if (ssl == NULL || SSL_set_fd(ssl, fd) != 1) {
        tls_print_errors(PROG, "SSL_new");
        SSL_free(ssl);
        return EXIT_FAILURE;
    }
    if (SSL_accept(ssl) <= 0) {
        char what[128];
        snprintf(what, sizeof what, "%s: handshake", peer);
        tls_print_errors(PROG, what); /* e.g. "wrong version number": not a TLS client */
        SSL_free(ssl);
        return EXIT_FAILURE;
    }
    char info[128];
    tls_describe(ssl, info, sizeof info);
    fprintf(stderr, PROG ": %s %s\n", peer, info);

    int status = EXIT_SUCCESS;
    char buf[16384];
    for (;;) {
        int n = SSL_read(ssl, buf, sizeof buf);
        if (n > 0) {
            if (SSL_write(ssl, buf, n) <= 0) { /* blocking socket: writes everything */
                tls_print_errors(PROG, "SSL_write");
                status = EXIT_FAILURE;
                break;
            }
            continue;
        }
        int err = SSL_get_error(ssl, n);
        if (err == SSL_ERROR_ZERO_RETURN) {
            SSL_shutdown(ssl); /* the client said goodbye (close_notify): answer it */
            fprintf(stderr, PROG ": %s closed\n", peer);
        } else {
            /* SSL_ERROR_SYSCALL, or SSL_ERROR_SSL "unexpected eof": the TCP connection
             * ended without close_notify. Data may have been truncated. */
            char what[128];
            snprintf(what, sizeof what, "%s: connection ended abnormally", peer);
            tls_print_errors(PROG, what);
            status = EXIT_FAILURE;
        }
        break;
    }
    SSL_free(ssl);
    return status;
}

int main(int argc, char *argv[]) {
    const char *port = "8443";
    int i = 1;
    if (argc > 2 && strcmp(argv[1], "-p") == 0) {
        port = argv[2];
        i = 3;
    }
    if (argc - i != 2) {
        fprintf(stderr, "usage: " PROG " [-p PORT] <cert.pem> <key.pem>\n");
        return EXIT_FAILURE;
    }

    signal(SIGPIPE, SIG_IGN); /* a write to a closed connection must not kill us */
    struct sigaction sa = {.sa_handler = reap_children, .sa_flags = SA_RESTART | SA_NOCLDSTOP};
    sigemptyset(&sa.sa_mask);
    sigaction(SIGCHLD, &sa, NULL);

    SSL_CTX *ctx = make_server_ctx(argv[i], argv[i + 1]);
    if (ctx == NULL) {
        return EXIT_FAILURE;
    }
    int lfd = tcp_listen(port);
    if (lfd < 0) {
        SSL_CTX_free(ctx);
        return EXIT_FAILURE;
    }
    fprintf(stderr, PROG ": listening on port %s\n", port);

    for (;;) {
        struct sockaddr_storage addr;
        socklen_t alen = sizeof addr;
        int fd = accept(lfd, (struct sockaddr *)&addr, &alen);
        if (fd < 0) {
            if (errno != EINTR) {
                perror("accept");
            }
            continue;
        }
        char peer[80];
        format_addr(&addr, alen, peer, sizeof peer);

        pid_t pid = fork();
        if (pid == 0) {
            close(lfd);
            int status = serve(ctx, fd, peer);
            close(fd);
            SSL_CTX_free(ctx);
            _exit(status);
        }
        if (pid < 0) {
            perror("fork");
        }
        close(fd); /* the child owns the connection now */
    }
}

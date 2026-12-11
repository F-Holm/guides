/* securechatd: the chat server of exercise 19, over TLS.
 *   securechatd [-p PORT] [-a CLIENT_CA] [-T HANDSHAKE_MS] <cert.pem> <key.pem> */
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "chat.h"
#include "net.h"
#include "tls.h"

static int wake_pipe[2] = {-1, -1};

static void on_signal(int sig) {
    int saved = errno;
    char c = (char)sig;
    (void)!write(wake_pipe[1], &c, 1); /* self-pipe trick, as in exercise 19 */
    errno = saved;
}

static int install_signals(void) {
    if (pipe(wake_pipe) != 0 || set_nonblocking(wake_pipe[0]) != 0 || set_nonblocking(wake_pipe[1]) != 0) {
        perror("pipe");
        return -1;
    }
    struct sigaction sa = {0};
    sa.sa_handler = on_signal;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    signal(SIGPIPE, SIG_IGN);
    return 0;
}

static void usage(void) {
    fprintf(stderr, "usage: securechatd [-p PORT] [-a CLIENT_CA] [-T HANDSHAKE_MS] <cert.pem> <key.pem>\n");
    exit(EXIT_FAILURE);
}

int main(int argc, char *argv[]) {
    const char *port = "8443";
    const char *client_ca = NULL;
    static struct server srv; /* static: the client array is large */
    srv.handshake_timeout_ms = 10000;

    int i = 1;
    for (; i + 1 < argc && argv[i][0] == '-'; i += 2) {
        if (strcmp(argv[i], "-p") == 0) {
            port = argv[i + 1];
        } else if (strcmp(argv[i], "-a") == 0) {
            client_ca = argv[i + 1];
        } else if (strcmp(argv[i], "-T") == 0) {
            srv.handshake_timeout_ms = atoi(argv[i + 1]);
        } else {
            usage();
        }
    }
    if (argc - i != 2 || srv.handshake_timeout_ms <= 0) {
        usage();
    }

    srv.ctx = tls_server_ctx(argv[i], argv[i + 1], client_ca);
    if (srv.ctx == NULL) {
        return EXIT_FAILURE;
    }
    srv.client_certs = client_ca != NULL;
    srv.listen_fd = tcp_listen(port);
    if (srv.listen_fd < 0 || set_nonblocking(srv.listen_fd) != 0 || install_signals() != 0) {
        SSL_CTX_free(srv.ctx);
        return EXIT_FAILURE;
    }
    fprintf(stderr, "securechatd: listening on port %s%s\n", port,
            srv.client_certs ? " (client certificates required)" : "");

    static struct pollfd fds[MAX_CLIENTS + 2];
    for (;;) {
        int timeout = server_check_deadlines(&srv); /* until the next handshake deadline */
        server_sweep(&srv);                         /* removes timed-out handshakes */

        fds[0] = (struct pollfd){.fd = srv.listen_fd, .events = POLLIN};
        fds[1] = (struct pollfd){.fd = wake_pipe[0], .events = POLLIN};
        for (size_t k = 0; k < srv.nclients; k++) {
            fds[k + 2] = (struct pollfd){.fd = srv.clients[k]->fd, .events = client_poll_events(srv.clients[k])};
        }
        nfds_t nfds = srv.nclients + 2;

        if (poll(fds, nfds, timeout) < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("poll");
            break;
        }
        if (fds[1].revents & POLLIN) {
            char sig;
            while (read(wake_pipe[0], &sig, 1) > 0) {
            }
            fprintf(stderr, "securechatd: signal %d, shutting down\n", sig);
            break;
        }

        size_t polled = nfds - 2; /* accept only appends, so indexes still match */
        for (size_t k = 0; k < polled; k++) {
            client_on_event(&srv, srv.clients[k], fds[k + 2].revents);
        }
        if (fds[0].revents & POLLIN) {
            server_accept(&srv);
        }
        server_sweep(&srv);
    }

    server_shutdown(&srv, "* server shutting down", 1000);
    close(srv.listen_fd);
    close(wake_pipe[0]);
    close(wake_pipe[1]);
    SSL_CTX_free(srv.ctx);
    return EXIT_SUCCESS;
}

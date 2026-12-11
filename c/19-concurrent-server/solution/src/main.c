#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "chat.h"
#include "net.h"

static int wake_pipe[2] = {-1, -1};

/* Async-signal-safe: only write() a byte; the main loop does the real work. */
static void on_signal(int sig) {
    int saved = errno;
    char c = (char)sig;
    (void)!write(wake_pipe[1], &c, 1);
    errno = saved;
}

static int install_signals(void) {
    if (pipe(wake_pipe) != 0 || set_nonblocking(wake_pipe[0]) != 0 ||
        set_nonblocking(wake_pipe[1]) != 0) {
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

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "usage: chatd <port>\n");
        return EXIT_FAILURE;
    }

    static struct server srv; /* static: the client array is large */
    srv.listen_fd = tcp_listen(argv[1]);
    if (srv.listen_fd < 0 || set_nonblocking(srv.listen_fd) != 0 || install_signals() != 0) {
        return EXIT_FAILURE;
    }
    fprintf(stderr, "chatd: listening on port %s\n", argv[1]);

    static struct pollfd fds[MAX_CLIENTS + 2];
    for (;;) {
        /* Rebuild the interest list every iteration: clients come and go. */
        fds[0] = (struct pollfd){.fd = srv.listen_fd, .events = POLLIN};
        fds[1] = (struct pollfd){.fd = wake_pipe[0], .events = POLLIN};
        for (size_t i = 0; i < srv.nclients; i++) {
            struct client *c = srv.clients[i];
            /* POLLOUT only when there is something to send, or poll never sleeps. */
            fds[i + 2] = (struct pollfd){.fd = c->fd, .events = POLLIN | (c->out_len ? POLLOUT : 0)};
        }
        nfds_t nfds = srv.nclients + 2;

        if (poll(fds, nfds, -1) < 0) {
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
            fprintf(stderr, "chatd: signal %d, shutting down\n", sig);
            break;
        }

        /* The clients array is only appended to (by accept) until the sweep, so
         * index i + 2 still matches clients[i] for the first nfds - 2 clients. */
        size_t polled = nfds - 2;
        for (size_t i = 0; i < polled; i++) {
            struct client *c = srv.clients[i];
            short re = fds[i + 2].revents;
            if (re & (POLLIN | POLLHUP | POLLERR)) {
                client_on_readable(&srv, c); /* reads EOF or the error, marking c dead */
            }
            if ((re & POLLOUT) && c->dead == NULL) {
                client_flush(c);
            }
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
    return EXIT_SUCCESS;
}

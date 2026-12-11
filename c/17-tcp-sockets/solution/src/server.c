#include <ctype.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "net.h"

#define MAX_FRAME 65536

static void reap_children(int sig) {
    (void)sig;
    int saved = errno; /* waitpid may change errno under the interrupted code */
    while (waitpid(-1, NULL, WNOHANG) > 0) {
    }
    errno = saved;
}

static int reply(int fd, const char *text) {
    return send_frame(fd, text, (uint32_t)strlen(text));
}

/* Builds the response for one request into out. Returns 1 if the client asked to quit. */
static int handle_request(char *req, unsigned long count, char *out, size_t outlen) {
    if (strncmp(req, "UPPER ", 6) == 0) {
        snprintf(out, outlen, "OK %s", req + 6);
        for (char *p = out + 3; *p != '\0'; p++) {
            *p = (char)toupper((unsigned char)*p);
        }
    } else if (strncmp(req, "REV ", 4) == 0) {
        const char *s = req + 4;
        size_t n = strlen(s);
        size_t k = 0;
        out[k++] = 'O';
        out[k++] = 'K';
        out[k++] = ' ';
        for (size_t i = n; i > 0 && k + 1 < outlen; i--) {
            out[k++] = s[i - 1];
        }
        out[k] = '\0';
    } else if (strcmp(req, "TIME") == 0) {
        time_t now = time(NULL);
        struct tm tm;
        gmtime_r(&now, &tm);
        strftime(out, outlen, "OK %Y-%m-%dT%H:%M:%SZ", &tm);
    } else if (strcmp(req, "STATS") == 0) {
        snprintf(out, outlen, "OK requests=%lu", count);
    } else if (strcmp(req, "QUIT") == 0) {
        snprintf(out, outlen, "OK bye");
        return 1;
    } else {
        snprintf(out, outlen, "ERR unknown command");
    }
    return 0;
}

static void serve_client(int fd, const char *peer) {
    static char req[MAX_FRAME + 1];
    static char resp[MAX_FRAME + 4];
    unsigned long count = 0;

    for (;;) {
        uint32_t len;
        int rc = recv_frame(fd, req, MAX_FRAME, &len);
        if (rc == NET_EOF) {
            break;
        }
        if (rc == NET_TOO_LARGE) {
            reply(fd, "ERR frame too large");
            break;
        }
        if (rc != NET_OK) {
            fprintf(stderr, "server: %s: %s\n", peer, strerror(errno));
            break;
        }
        req[len] = '\0';
        count++;
        int quit = handle_request(req, count, resp, sizeof resp);
        if (reply(fd, resp) != NET_OK || quit) {
            break;
        }
    }
    fprintf(stderr, "server: disconnect %s (%lu requests)\n", peer, count);
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "usage: server <port>\n");
        return EXIT_FAILURE;
    }

    signal(SIGPIPE, SIG_IGN); /* a vanished client must not kill us */
    struct sigaction sa = {0};
    sa.sa_handler = reap_children;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART; /* accept() resumes after SIGCHLD */
    sigaction(SIGCHLD, &sa, NULL);

    int lfd = tcp_listen(argv[1]);
    if (lfd < 0) {
        return EXIT_FAILURE;
    }
    fprintf(stderr, "server: listening on port %s\n", argv[1]);

    for (;;) {
        struct sockaddr_storage addr;
        socklen_t addrlen = sizeof addr;
        int cfd = accept(lfd, (struct sockaddr *)&addr, &addrlen);
        if (cfd < 0) {
            if (errno != EINTR) {
                perror("accept");
            }
            continue;
        }

        char peer[128];
        format_addr(&addr, addrlen, peer, sizeof peer);
        fprintf(stderr, "server: connect %s\n", peer);

        pid_t pid = fork();
        if (pid == 0) {
            close(lfd); /* the child only talks to its client */
            serve_client(cfd, peer);
            close(cfd);
            _exit(0);
        }
        if (pid < 0) {
            perror("fork");
        }
        close(cfd); /* the parent does not talk to the client: close or leak it */
    }
}

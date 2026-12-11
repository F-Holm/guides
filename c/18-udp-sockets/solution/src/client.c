#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <poll.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#include "proto.h"

#define MAX_DELAY_MS 3200

static int udp_connect(const char *host, const char *port) {
    struct addrinfo hints = {0};
    struct addrinfo *res;
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_DGRAM;
    int rc = getaddrinfo(host, port, &hints, &res);
    if (rc != 0) {
        fprintf(stderr, "%s: %s\n", host, gai_strerror(rc));
        return -1;
    }
    int fd = -1;
    for (struct addrinfo *ai = res; ai != NULL && fd < 0; ai = ai->ai_next) {
        fd = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
        /* connect() on UDP sends nothing: it fixes the peer and filters replies. */
        if (fd >= 0 && connect(fd, ai->ai_addr, ai->ai_addrlen) != 0) {
            close(fd);
            fd = -1;
        }
    }
    freeaddrinfo(res);
    if (fd < 0) {
        perror("connect");
    }
    return fd;
}

static uint32_t random_id(void) {
    uint32_t id = 0;
    int fd = open("/dev/urandom", O_RDONLY);
    if (fd < 0 || read(fd, &id, sizeof id) != (ssize_t)sizeof id) {
        id = (uint32_t)time(NULL) ^ ((uint32_t)getpid() << 16); /* weak fallback */
    }
    if (fd >= 0) {
        close(fd);
    }
    return id;
}

static int parse_command(const char *name, uint8_t *type, int nargs) {
    static const struct {
        const char *name;
        uint8_t type;
        int min_args;
    } cmds[] = {{"PING", MSG_PING, 0}, {"GET", MSG_GET, 1}, {"SET", MSG_SET, 2}, {"INCR", MSG_INCR, 1}};
    for (size_t i = 0; i < sizeof cmds / sizeof cmds[0]; i++) {
        if (strcmp(name, cmds[i].name) == 0 && nargs >= cmds[i].min_args) {
            *type = cmds[i].type;
            return 0;
        }
    }
    return -1;
}

static void usage(void) {
    fprintf(stderr, "usage: udpkv [-v] [-n ATTEMPTS] [-t MS] <host> <port> "
                    "PING | GET key | SET key value | INCR key\n");
    exit(EXIT_FAILURE);
}

int main(int argc, char *argv[]) {
    bool verbose = false;
    int attempts = 5;
    int timeout_ms = 200;
    int i = 1;
    for (; i < argc && argv[i][0] == '-'; i++) {
        if (strcmp(argv[i], "-v") == 0) {
            verbose = true;
        } else if (strcmp(argv[i], "-n") == 0 && i + 1 < argc) {
            attempts = atoi(argv[++i]);
        } else if (strcmp(argv[i], "-t") == 0 && i + 1 < argc) {
            timeout_ms = atoi(argv[++i]);
        } else {
            usage();
        }
    }
    if (argc - i < 3 || attempts < 1 || timeout_ms < 1) {
        usage();
    }
    const char *host = argv[i], *port = argv[i + 1];

    struct message req = {0};
    if (parse_command(argv[i + 2], &req.type, argc - i - 3) != 0) {
        usage();
    }
    /* Payload: the remaining words joined by spaces ("key value with spaces"). */
    for (int k = i + 3; k < argc; k++) {
        int w = snprintf(req.payload + req.len, sizeof req.payload - req.len, "%s%s",
                         k > i + 3 ? " " : "", argv[k]);
        if (w < 0 || req.len + (size_t)w >= PROTO_MAX_PAYLOAD) {
            fprintf(stderr, "udpkv: request too long\n");
            return EXIT_FAILURE;
        }
        req.len += (size_t)w;
    }
    req.id = random_id();

    int fd = udp_connect(host, port);
    if (fd < 0) {
        return EXIT_FAILURE;
    }
    uint8_t out[PROTO_MAX_DATAGRAM];
    size_t out_len = proto_encode(&req, out);

    int delay = timeout_ms;
    for (int attempt = 1; attempt <= attempts; attempt++) {
        if (send(fd, out, out_len, 0) < 0) { /* the same id on every attempt */
            perror("send");
            return EXIT_FAILURE;
        }

        struct timespec start;
        clock_gettime(CLOCK_MONOTONIC, &start);
        for (;;) {
            struct timespec now;
            clock_gettime(CLOCK_MONOTONIC, &now);
            long elapsed = (now.tv_sec - start.tv_sec) * 1000 + (now.tv_nsec - start.tv_nsec) / 1000000;
            if (elapsed >= delay) {
                break;
            }
            struct pollfd p = {.fd = fd, .events = POLLIN};
            int r = poll(&p, 1, (int)(delay - elapsed));
            if (r < 0 && errno != EINTR) {
                perror("poll");
                return EXIT_FAILURE;
            }
            if (r <= 0) {
                continue;
            }

            uint8_t in[PROTO_MAX_DATAGRAM + 1];
            ssize_t n = recv(fd, in, sizeof in, 0);
            struct message resp;
            if (n < 0) {
                if (errno == ECONNREFUSED) { /* ICMP: nobody listens on that port */
                    fprintf(stderr, "udpkv: connection refused\n");
                    return 2;
                }
                continue;
            }
            if (proto_decode(in, (size_t)n, &resp) != 0 || resp.id != req.id) {
                continue; /* garbage, or a late answer to something else */
            }
            if (verbose) {
                fprintf(stderr, "attempt %d (id %u): ok\n", attempt, (unsigned)req.id);
            }
            puts(resp.payload);
            close(fd);
            return resp.type == MSG_OK ? EXIT_SUCCESS : EXIT_FAILURE;
        }

        if (verbose) {
            fprintf(stderr, "attempt %d (id %u): timeout after %d ms\n", attempt, (unsigned)req.id,
                    delay);
        }
        delay = delay * 2 > MAX_DELAY_MS ? MAX_DELAY_MS : delay * 2; /* exponential backoff */
    }

    fprintf(stderr, "udpkv: no response after %d attempts\n", attempts);
    close(fd);
    return 2;
}

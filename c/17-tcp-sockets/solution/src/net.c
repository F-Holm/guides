#include "net.h"

#include <arpa/inet.h>
#include <errno.h>
#include <netdb.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#ifdef MSG_NOSIGNAL
#define SEND_FLAGS MSG_NOSIGNAL /* Linux: EPIPE instead of SIGPIPE */
#else
#define SEND_FLAGS 0 /* elsewhere: ignore SIGPIPE in main() */
#endif

static int try_listen(const struct addrinfo *ai) {
    int fd = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
    if (fd < 0) {
        return -1;
    }
    int one = 1;
    int zero = 0;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    if (ai->ai_family == AF_INET6) {
        /* Dual stack: also accept IPv4 clients, as ::ffff:a.b.c.d */
        setsockopt(fd, IPPROTO_IPV6, IPV6_V6ONLY, &zero, sizeof zero);
    }
    if (bind(fd, ai->ai_addr, ai->ai_addrlen) == 0 && listen(fd, SOMAXCONN) == 0) {
        return fd;
    }
    int saved = errno;
    close(fd);
    errno = saved;
    return -1;
}

int tcp_listen(const char *port) {
    struct addrinfo hints = {0};
    struct addrinfo *res;
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE; /* wildcard address: every interface */

    int rc = getaddrinfo(NULL, port, &hints, &res);
    if (rc != 0) {
        fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(rc));
        return -1;
    }

    /* Two passes: IPv6 first (it can serve both families), then anything. */
    int fd = -1;
    for (int pass = 0; pass < 2 && fd < 0; pass++) {
        for (struct addrinfo *ai = res; ai != NULL && fd < 0; ai = ai->ai_next) {
            if (pass == 0 && ai->ai_family != AF_INET6) {
                continue;
            }
            fd = try_listen(ai);
        }
    }
    if (fd < 0) {
        perror("listen");
    }
    freeaddrinfo(res);
    return fd;
}

int tcp_connect(const char *host, const char *port) {
    struct addrinfo hints = {0};
    struct addrinfo *res;
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    int rc = getaddrinfo(host, port, &hints, &res);
    if (rc != 0) {
        fprintf(stderr, "%s: %s\n", host, gai_strerror(rc));
        return -1;
    }

    int fd = -1;
    int last_errno = 0;
    for (struct addrinfo *ai = res; ai != NULL; ai = ai->ai_next) {
        fd = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
        if (fd < 0) {
            last_errno = errno;
            continue;
        }
        if (connect(fd, ai->ai_addr, ai->ai_addrlen) == 0) {
            break;
        }
        last_errno = errno;
        close(fd);
        fd = -1;
    }
    freeaddrinfo(res);
    if (fd < 0) {
        fprintf(stderr, "connect %s:%s: %s\n", host, port, strerror(last_errno));
    }
    return fd;
}

int send_all(int fd, const void *buf, size_t len) {
    const char *p = buf;
    while (len > 0) {
        ssize_t n = send(fd, p, len, SEND_FLAGS);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return NET_ERROR;
        }
        p += n;
        len -= (size_t)n;
    }
    return NET_OK;
}

int recv_all(int fd, void *buf, size_t len) {
    char *p = buf;
    size_t got = 0;
    while (got < len) {
        ssize_t n = recv(fd, p + got, len - got, 0);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return NET_ERROR;
        }
        if (n == 0) {
            if (got == 0) {
                return NET_EOF;
            }
            errno = ECONNRESET; /* closed in the middle of a message */
            return NET_ERROR;
        }
        got += (size_t)n;
    }
    return NET_OK;
}

int send_frame(int fd, const char *data, uint32_t len) {
    uint32_t be = htonl(len);
    if (send_all(fd, &be, sizeof be) != NET_OK) {
        return NET_ERROR;
    }
    return send_all(fd, data, len);
}

int recv_frame(int fd, char *buf, uint32_t max, uint32_t *len) {
    uint32_t be;
    int rc = recv_all(fd, &be, sizeof be);
    if (rc != NET_OK) {
        return rc;
    }
    uint32_t n = ntohl(be);
    if (n > max) {
        return NET_TOO_LARGE; /* never trust a length from the network */
    }
    rc = recv_all(fd, buf, n);
    if (rc == NET_EOF) {
        errno = ECONNRESET;
        return n == 0 ? NET_OK : NET_ERROR;
    }
    if (rc == NET_OK) {
        *len = n;
    }
    return rc;
}

void format_addr(const void *sockaddr, unsigned addrlen, char *out, size_t outlen) {
    char host[INET6_ADDRSTRLEN]; /* NI_MAXHOST/NI_MAXSERV are not POSIX */
    char serv[16];
    if (getnameinfo(sockaddr, (socklen_t)addrlen, host, sizeof host, serv, sizeof serv,
                    NI_NUMERICHOST | NI_NUMERICSERV) == 0) {
        snprintf(out, outlen, "%s:%s", host, serv);
    } else {
        snprintf(out, outlen, "?");
    }
}

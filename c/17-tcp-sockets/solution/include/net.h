#ifndef NET_H
#define NET_H

#include <stddef.h>
#include <stdint.h>

enum {
    NET_OK = 0,
    NET_ERROR = -1,     /* errno is set */
    NET_EOF = 1,        /* the peer closed the connection cleanly, before any byte */
    NET_TOO_LARGE = -2, /* a frame announced more than the allowed maximum */
};

/* Returns a listening TCP socket on `port` (all interfaces; IPv6 dual-stack
 * when available), or -1 with a message printed to stderr. */
int tcp_listen(const char *port);

/* Returns a socket connected to host:port, or -1 with a message printed. */
int tcp_connect(const char *host, const char *port);

/* Transfers exactly len bytes, retrying short transfers and EINTR. */
int send_all(int fd, const void *buf, size_t len);
int recv_all(int fd, void *buf, size_t len); /* NET_OK, NET_EOF or NET_ERROR */

/* Frames: a u32 length in network byte order, then the payload. */
int send_frame(int fd, const char *data, uint32_t len);
/* Receives a frame into buf (at most max bytes). On NET_TOO_LARGE the payload
 * is left unread: the caller should close the connection. */
int recv_frame(int fd, char *buf, uint32_t max, uint32_t *len);

/* Formats a socket address as "host:port" (numeric). */
void format_addr(const void *sockaddr, unsigned addrlen, char *out, size_t outlen);

#endif /* NET_H */

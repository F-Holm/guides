#ifndef NET_H
#define NET_H

#include <stddef.h>

/* From exercises 17 and 19. */

/* A listening TCP socket on `port` (dual-stack when possible), or -1 after a message. */
int tcp_listen(const char *port);

/* A socket connected to host:port, or -1 after a message. */
int tcp_connect(const char *host, const char *port);

/* Formats a socket address as "host:port". */
void format_addr(const void *sockaddr, unsigned addrlen, char *out, size_t outlen);

/* Sets O_NONBLOCK; 0 or -1. */
int set_nonblocking(int fd);

#endif /* NET_H */

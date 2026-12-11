#ifndef NET_H
#define NET_H

/* Listening TCP socket on `port`, dual-stack when possible (see exercise 17). */
int tcp_listen(const char *port);

/* Sets O_NONBLOCK. Returns 0 or -1. */
int set_nonblocking(int fd);

#endif /* NET_H */

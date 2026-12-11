#ifndef NET_H
#define NET_H

/* Listening TCP socket on `port`, dual-stack when possible (see exercise 17). */
int tcp_listen(const char *port);

#endif /* NET_H */

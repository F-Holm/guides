#ifndef CHAT_H
#define CHAT_H

#include <stdbool.h>
#include <stddef.h>

#define MAX_CLIENTS 1024
#define MAX_LINE 512
#define MAX_OUTPUT (64 * 1024)
#define MAX_NICK 16

struct client {
    int fd;
    char nick[MAX_NICK + 1];
    char in[MAX_LINE + 2]; /* a partial line, waiting for its '\n' */
    size_t in_len;
    char *out; /* bytes waiting to be sent */
    size_t out_len;
    size_t out_cap;
    const char *dead; /* non-NULL: the reason it must be removed */
};

struct server {
    int listen_fd;
    struct client *clients[MAX_CLIENTS];
    size_t nclients;
    unsigned next_guest;
};

/* Accepts every pending connection. */
void server_accept(struct server *s);

/* Reads what is available and handles every complete line. */
void client_on_readable(struct server *s, struct client *c);

/* Sends as much queued output as the socket accepts. */
void client_flush(struct client *c);

/* Removes the clients marked dead, announcing their departure. */
void server_sweep(struct server *s);

/* Queues a message for everyone and tries to deliver it within timeout_ms,
 * then closes every connection. */
void server_shutdown(struct server *s, const char *message, int timeout_ms);

#endif /* CHAT_H */

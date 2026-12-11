#ifndef CHAT_H
#define CHAT_H

#include <stdbool.h>
#include <stddef.h>

#include <openssl/ssl.h>

#define MAX_CLIENTS 1024
#define MAX_LINE 512
#define MAX_OUTPUT (64 * 1024)
#define MAX_NICK 16

struct client {
    int fd;
    SSL *ssl;
    bool ready;            /* the TLS handshake has completed */
    bool joined;           /* announced to the others ("* x joined") */
    bool want_write;       /* OpenSSL needs the socket writable to make progress */
    bool tls_broken;       /* fatal TLS error: never call SSL_shutdown on it */
    long long deadline_ms; /* end of the allowed handshake time */
    char peer[64];
    char nick[MAX_NICK + 1];
    bool nick_locked;      /* the nick comes from the client certificate */
    char in[MAX_LINE + 2]; /* a partial line, waiting for its '\n' */
    size_t in_len;
    char *out;             /* plaintext waiting to be encrypted and sent */
    size_t out_len;
    size_t out_cap;
    const char *dead;      /* non-NULL: the reason it must be removed */
};

struct server {
    int listen_fd;
    SSL_CTX *ctx;
    bool client_certs;     /* mutual TLS: the nick is the certificate's CN */
    int handshake_timeout_ms;
    struct client *clients[MAX_CLIENTS];
    size_t nclients;
    unsigned next_guest;
};

long long now_ms(void);

/* Accepts every pending connection and starts its TLS handshake. */
void server_accept(struct server *s);

/* Makes progress on a client after poll() reported activity: the handshake,
 * reading lines, and writing queued output. */
void client_on_event(struct server *s, struct client *c, short revents);

/* The poll() events this client is waiting for. */
short client_poll_events(const struct client *c);

/* Marks clients whose handshake took too long; returns the poll() timeout
 * until the next deadline (-1 for none). */
int server_check_deadlines(struct server *s);

/* Removes the clients marked dead, announcing their departure. */
void server_sweep(struct server *s);

/* Queues a message for everyone, tries to deliver it within timeout_ms, and
 * closes every connection with a TLS close_notify. */
void server_shutdown(struct server *s, const char *message, int timeout_ms);

#endif /* CHAT_H */

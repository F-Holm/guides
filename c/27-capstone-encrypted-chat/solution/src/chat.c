/* The chat logic of exercise 19, over non-blocking TLS connections.
 *
 * Each connection goes through: TCP accepted -> TLS handshake (bounded by a
 * deadline) -> ready (lines in, lines out) -> dead (swept, close_notify sent
 * when the TLS session is still healthy). Every OpenSSL call may return
 * SSL_ERROR_WANT_READ or SSL_ERROR_WANT_WRITE: the operation is then retried
 * when poll() says the socket is ready, never by blocking. */
#include "chat.h"

#include <ctype.h>
#include <errno.h>
#include <poll.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#include <openssl/err.h>
#include <openssl/x509.h>

#include "net.h"
#include "tls.h"

#define LOG(...) fprintf(stderr, "securechatd: " __VA_ARGS__)

long long now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static void mark_dead(struct client *c, const char *reason) {
    if (c->dead == NULL) {
        c->dead = reason;
    }
}

/* A fatal TLS or socket error: log OpenSSL's reason, and never send close_notify. */
static void tls_fail(struct client *c, const char *what) {
    char reason[160];
    LOG("%s: %s: %s\n", c->peer, what, tls_last_error(reason, sizeof reason));
    c->tls_broken = true;
    mark_dead(c, what);
}

/* --- output ---------------------------------------------------------------------- */

#if defined(__GNUC__)
__attribute__((format(printf, 2, 3)))
#endif
static void client_send(struct client *c, const char *fmt, ...) {
    if (c->dead != NULL) {
        return;
    }
    char line[MAX_LINE + 128];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(line, sizeof line - 1, fmt, ap);
    va_end(ap);
    if (n < 0) {
        return;
    }
    size_t len = (size_t)n < sizeof line - 1 ? (size_t)n : sizeof line - 2;
    line[len++] = '\n';

    if (c->out_len + len > MAX_OUTPUT) {
        mark_dead(c, "too slow (output buffer full)");
        return;
    }
    if (c->out_len + len > c->out_cap) {
        size_t cap = c->out_cap ? c->out_cap * 2 : 1024;
        while (cap < c->out_len + len) {
            cap *= 2;
        }
        char *p = realloc(c->out, cap); /* may move: SSL_MODE_ACCEPT_MOVING_WRITE_BUFFER */
        if (p == NULL) {
            mark_dead(c, "out of memory");
            return;
        }
        c->out = p;
        c->out_cap = cap;
    }
    memcpy(c->out + c->out_len, line, len);
    c->out_len += len;
}

/* Sends to every connected (handshake done) client except `except`. */
#if defined(__GNUC__)
__attribute__((format(printf, 3, 4)))
#endif
static void broadcast(struct server *s, const struct client *except, const char *fmt, ...) {
    char line[MAX_LINE + 128];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    for (size_t i = 0; i < s->nclients; i++) {
        if (s->clients[i] != except && s->clients[i]->ready) {
            client_send(s->clients[i], "%s", line);
        }
    }
}

/* Encrypts and sends as much queued output as the socket accepts. */
static void client_flush(struct client *c) {
    while (c->ready && c->dead == NULL && c->out_len > 0) {
        ERR_clear_error();
        /* After WANT_WRITE, OpenSSL requires the retry to pass the same data
         * again. We only ever append to `out`, so its start is unchanged. */
        int n = SSL_write(c->ssl, c->out, c->out_len > (size_t)1 << 30 ? 1 << 30 : (int)c->out_len);
        if (n > 0) {
            memmove(c->out, c->out + n, c->out_len - (size_t)n);
            c->out_len -= (size_t)n;
            c->want_write = false;
            continue;
        }
        switch (SSL_get_error(c->ssl, n)) {
        case SSL_ERROR_WANT_WRITE:
            c->want_write = true; /* socket buffer full: wait for POLLOUT */
            return;
        case SSL_ERROR_WANT_READ:
            return; /* TLS needs to read first (POLLIN is always watched) */
        default:
            tls_fail(c, "send failed");
            return;
        }
    }
}

/* --- commands (as in exercise 19) --------------------------------------------------- */

static struct client *find_nick(struct server *s, const char *nick) {
    for (size_t i = 0; i < s->nclients; i++) {
        struct client *o = s->clients[i];
        if (o->ready && o->dead == NULL && strcmp(o->nick, nick) == 0) {
            return o;
        }
    }
    return NULL;
}

static bool valid_nick(const char *nick) {
    size_t len = strlen(nick);
    if (len == 0 || len > MAX_NICK) {
        return false;
    }
    for (const char *p = nick; *p != '\0'; p++) {
        if (!isalnum((unsigned char)*p) && *p != '_' && *p != '-') {
            return false;
        }
    }
    return true;
}

static void cmd_nick(struct server *s, struct client *c, const char *arg) {
    if (c->nick_locked) {
        client_send(c, "* your nick comes from your certificate");
    } else if (!valid_nick(arg)) {
        client_send(c, "* invalid nick: use 1-%d letters, digits, _ or -", MAX_NICK);
    } else if (find_nick(s, arg) != NULL) {
        client_send(c, "* nick %s is taken", arg);
    } else {
        LOG("%s: %s is now %s\n", c->peer, c->nick, arg);
        broadcast(s, NULL, "* %s is now %s", c->nick, arg);
        snprintf(c->nick, sizeof c->nick, "%s", arg);
    }
}

static void cmd_who(struct server *s, struct client *c) {
    char list[MAX_LINE];
    size_t len = 0;
    list[0] = '\0';
    for (size_t i = 0; i < s->nclients; i++) {
        const struct client *o = s->clients[i];
        if (!o->ready || o->dead != NULL) {
            continue;
        }
        int n = snprintf(list + len, sizeof list - len, "%s%s", len ? ", " : "", o->nick);
        if (n < 0 || (size_t)n >= sizeof list - len) {
            break;
        }
        len += (size_t)n;
    }
    client_send(c, "* online: %s", list);
}

static void cmd_msg(struct server *s, struct client *c, char *arg) {
    char *text = strchr(arg, ' ');
    if (text == NULL || text[1] == '\0') {
        client_send(c, "* usage: /msg <nick> <text>");
        return;
    }
    *text++ = '\0';
    struct client *to = find_nick(s, arg);
    if (to == NULL) {
        client_send(c, "* no such nick: %s", arg);
    } else {
        client_send(to, "[private] %s: %s", c->nick, text);
    }
}

static void handle_line(struct server *s, struct client *c, char *line) {
    if (line[0] == '\0') {
        return;
    }
    if (strncmp(line, "/nick ", 6) == 0) {
        cmd_nick(s, c, line + 6);
    } else if (strcmp(line, "/who") == 0) {
        cmd_who(s, c);
    } else if (strncmp(line, "/msg ", 5) == 0) {
        cmd_msg(s, c, line + 5);
    } else if (strcmp(line, "/quit") == 0) {
        client_send(c, "* bye");
        mark_dead(c, "quit");
    } else if (line[0] == '/') {
        client_send(c, "* unknown command");
    } else {
        broadcast(s, c, "%s: %s", c->nick, line);
    }
}

/* --- input --------------------------------------------------------------------------- */

static void client_read(struct server *s, struct client *c) {
    while (c->dead == NULL) {
        ERR_clear_error();
        int n = SSL_read(c->ssl, c->in + c->in_len, (int)(sizeof c->in - 1 - c->in_len));
        if (n <= 0) {
            switch (SSL_get_error(c->ssl, n)) {
            case SSL_ERROR_WANT_READ:
                return; /* everything buffered (socket and OpenSSL) has been consumed */
            case SSL_ERROR_WANT_WRITE:
                c->want_write = true;
                return;
            case SSL_ERROR_ZERO_RETURN:
                mark_dead(c, "connection closed"); /* close_notify: a clean goodbye */
                return;
            default:
                tls_fail(c, "connection lost"); /* includes EOF without close_notify */
                return;
            }
        }
        c->in_len += (size_t)n;

        char *start = c->in;
        char *nl;
        while (c->dead == NULL && (nl = memchr(start, '\n', c->in_len - (size_t)(start - c->in)))) {
            *nl = '\0';
            if (nl > start && nl[-1] == '\r') {
                nl[-1] = '\0';
            }
            handle_line(s, c, start);
            start = nl + 1;
        }
        c->in_len -= (size_t)(start - c->in);
        memmove(c->in, start, c->in_len);

        if (c->in_len > MAX_LINE) {
            client_send(c, "* line too long");
            mark_dead(c, "line too long");
        }
    }
}

/* --- the handshake --------------------------------------------------------------------- */

/* With client certificates, the nick is the certificate's Common Name. */
static bool nick_from_certificate(struct server *s, struct client *c) {
    char cn[MAX_NICK + 8] = "";
    X509 *cert = SSL_get0_peer_certificate(c->ssl); /* verified by OpenSSL already */
    if (cert != NULL) {
        X509_NAME_get_text_by_NID(X509_get_subject_name(cert), NID_commonName, cn, sizeof cn);
    }
    if (!valid_nick(cn)) {
        LOG("%s: certificate CN is not a valid nick\n", c->peer);
        return false;
    }
    if (find_nick(s, cn) != NULL) {
        LOG("%s: %s is already connected\n", c->peer, cn);
        client_send(c, "* %s is already connected", cn);
        return false;
    }
    memcpy(c->nick, cn, strlen(cn) + 1); /* valid_nick: at most MAX_NICK characters */
    c->nick_locked = true;
    return true;
}

static void client_handshake(struct server *s, struct client *c) {
    ERR_clear_error();
    int rc = SSL_do_handshake(c->ssl);
    if (rc != 1) {
        switch (SSL_get_error(c->ssl, rc)) {
        case SSL_ERROR_WANT_READ:
            c->want_write = false;
            return;
        case SSL_ERROR_WANT_WRITE:
            c->want_write = true;
            return;
        default:
            tls_fail(c, "handshake failed"); /* plain TCP client, bad certificate, ... */
            return;
        }
    }
    c->want_write = false;
    c->ready = true;
    if (s->client_certs) {
        if (!nick_from_certificate(s, c)) {
            mark_dead(c, "rejected");
            return;
        }
    } else {
        snprintf(c->nick, sizeof c->nick, "guest%u", ++s->next_guest);
    }

    size_t online = 0;
    for (size_t i = 0; i < s->nclients; i++) {
        online += s->clients[i]->joined && s->clients[i]->dead == NULL;
    }
    LOG("%s: %s connected, %s %s (%zu online)\n", c->peer, c->nick, SSL_get_version(c->ssl),
        SSL_get_cipher_name(c->ssl), online + 1);
    client_send(c, "* welcome, %s! commands: /nick /who /msg /quit", c->nick);
    broadcast(s, c, "* %s joined", c->nick);
    c->joined = true;
}

/* --- events ------------------------------------------------------------------------------- */

short client_poll_events(const struct client *c) {
    bool out = c->want_write || (c->ready && c->out_len > 0);
    return (short)(POLLIN | (out ? POLLOUT : 0));
}

void client_on_event(struct server *s, struct client *c, short revents) {
    if (revents == 0 || c->dead != NULL) {
        return;
    }
    if (!c->ready) {
        client_handshake(s, c);
        if (!c->ready || c->dead != NULL) {
            return;
        }
        /* Fall through: application data may already be buffered inside OpenSSL. */
    }
    /* Both directions are attempted on any event: a TLS read may need the socket
     * writable and vice versa, and both return WANT_* harmlessly otherwise. */
    client_read(s, c);
    client_flush(c);
}

int server_check_deadlines(struct server *s) {
    long long now = now_ms();
    long long next = -1;
    for (size_t i = 0; i < s->nclients; i++) {
        struct client *c = s->clients[i];
        if (c->ready || c->dead != NULL) {
            continue;
        }
        if (now >= c->deadline_ms) {
            LOG("%s: handshake timeout\n", c->peer);
            c->tls_broken = true;
            mark_dead(c, "handshake timeout");
        } else if (next < 0 || c->deadline_ms - now < next) {
            next = c->deadline_ms - now;
        }
    }
    return (int)next;
}

/* --- connections ----------------------------------------------------------------------------- */

void server_accept(struct server *s) {
    for (;;) {
        struct sockaddr_storage addr;
        socklen_t alen = sizeof addr;
        int fd = accept(s->listen_fd, (struct sockaddr *)&addr, &alen);
        if (fd < 0) {
            if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
                perror("accept");
            }
            return;
        }
        if (s->nclients == MAX_CLIENTS) {
            close(fd); /* no TLS session yet, so no way to say why */
            continue;
        }
        struct client *c = calloc(1, sizeof *c);
        SSL *ssl = c ? SSL_new(s->ctx) : NULL;
        if (ssl == NULL || set_nonblocking(fd) != 0 || SSL_set_fd(ssl, fd) != 1) {
            SSL_free(ssl);
            free(c);
            close(fd);
            continue;
        }
        SSL_set_accept_state(ssl); /* SSL_do_handshake will act as the server */
        c->fd = fd;
        c->ssl = ssl;
        c->deadline_ms = now_ms() + s->handshake_timeout_ms;
        format_addr(&addr, (unsigned)alen, c->peer, sizeof c->peer);
        snprintf(c->nick, sizeof c->nick, "-");
        s->clients[s->nclients++] = c;
    }
}

static void client_free(struct client *c) {
    if (c->ready && !c->tls_broken) {
        SSL_shutdown(c->ssl); /* send close_notify; non-blocking, best effort */
    }
    SSL_free(c->ssl);
    close(c->fd);
    free(c->out);
    free(c);
}

void server_sweep(struct server *s) {
    for (;;) {
        size_t i = 0;
        while (i < s->nclients && s->clients[i]->dead == NULL) {
            i++;
        }
        if (i == s->nclients) {
            return;
        }
        struct client *c = s->clients[i];
        memmove(&s->clients[i], &s->clients[i + 1], (s->nclients - i - 1) * sizeof s->clients[0]);
        s->nclients--;

        bool was_online = c->joined;
        char nick[MAX_NICK + 1];
        snprintf(nick, sizeof nick, "%s", c->nick);
        LOG("%s: %s disconnected: %s\n", c->peer, nick, c->dead);
        if (!c->tls_broken) {
            c->dead = NULL; /* allow one last flush ("* bye", "* line too long") */
            client_flush(c);
        }
        client_free(c);
        if (was_online) {
            broadcast(s, NULL, "* %s left", nick);
        }
    }
}

void server_shutdown(struct server *s, const char *message, int timeout_ms) {
    broadcast(s, NULL, "%s", message);
    long long end = now_ms() + timeout_ms;
    for (;;) {
        struct pollfd fds[MAX_CLIENTS];
        nfds_t n = 0;
        for (size_t i = 0; i < s->nclients; i++) {
            struct client *c = s->clients[i];
            if (c->ready && c->dead == NULL && c->out_len > 0) {
                fds[n++] = (struct pollfd){.fd = c->fd, .events = POLLOUT};
            }
        }
        long long left = end - now_ms();
        if (n == 0 || left <= 0) {
            break;
        }
        poll(fds, n, (int)left);
        for (size_t i = 0; i < s->nclients; i++) {
            client_flush(s->clients[i]);
        }
    }
    for (size_t i = 0; i < s->nclients; i++) {
        client_free(s->clients[i]);
    }
    s->nclients = 0;
}

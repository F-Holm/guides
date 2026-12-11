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

#include "net.h"

#ifdef MSG_NOSIGNAL
#define SEND_FLAGS MSG_NOSIGNAL
#else
#define SEND_FLAGS 0
#endif

static void mark_dead(struct client *c, const char *reason) {
    if (c->dead == NULL) {
        c->dead = reason;
    }
}

/* --- output ------------------------------------------------------------------- */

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
        mark_dead(c, "too slow (output buffer full)"); /* backpressure */
        return;
    }
    if (c->out_len + len > c->out_cap) {
        size_t cap = c->out_cap ? c->out_cap * 2 : 1024;
        while (cap < c->out_len + len) {
            cap *= 2;
        }
        char *p = realloc(c->out, cap);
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

/* Sends to every live client except `except` (which may be NULL). */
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
        if (s->clients[i] != except) {
            client_send(s->clients[i], "%s", line);
        }
    }
}

void client_flush(struct client *c) {
    size_t sent = 0;
    while (sent < c->out_len) {
        ssize_t n = send(c->fd, c->out + sent, c->out_len - sent, SEND_FLAGS);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            if (errno != EAGAIN && errno != EWOULDBLOCK) {
                mark_dead(c, "send failed");
            }
            break; /* the socket buffer is full: wait for POLLOUT */
        }
        sent += (size_t)n;
    }
    memmove(c->out, c->out + sent, c->out_len - sent);
    c->out_len -= sent;
}

/* --- commands -------------------------------------------------------------------- */

static struct client *find_nick(struct server *s, const char *nick) {
    for (size_t i = 0; i < s->nclients; i++) {
        if (s->clients[i]->dead == NULL && strcmp(s->clients[i]->nick, nick) == 0) {
            return s->clients[i];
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
    if (!valid_nick(arg)) {
        client_send(c, "* invalid nick: use 1-%d letters, digits, _ or -", MAX_NICK);
    } else if (find_nick(s, arg) != NULL) {
        client_send(c, "* nick %s is taken", arg);
    } else {
        fprintf(stderr, "chatd: fd %d: %s is now %s\n", c->fd, c->nick, arg);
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
        if (o->dead != NULL) {
            continue;
        }
        int n = snprintf(list + len, sizeof list - len, "%s%s", len ? ", " : "", o->nick);
        if (n < 0 || (size_t)n >= sizeof list - len) {
            break; /* list full: truncate */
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

/* --- input ---------------------------------------------------------------------- */

void client_on_readable(struct server *s, struct client *c) {
    while (c->dead == NULL) {
        ssize_t n = recv(c->fd, c->in + c->in_len, sizeof c->in - 1 - c->in_len, 0);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            if (errno != EAGAIN && errno != EWOULDBLOCK) {
                mark_dead(c, "receive failed");
            }
            return; /* nothing more for now */
        }
        if (n == 0) {
            mark_dead(c, "connection closed");
            return;
        }
        c->in_len += (size_t)n;

        /* Handle every complete line; keep the incomplete tail. */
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

/* --- connections ------------------------------------------------------------------ */

void server_accept(struct server *s) {
    for (;;) {
        int fd = accept(s->listen_fd, NULL, NULL);
        if (fd < 0) {
            if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
                perror("accept");
            }
            return; /* EAGAIN: no more pending connections */
        }
        if (s->nclients == MAX_CLIENTS) {
            static const char full[] = "* server full\n";
            (void)send(fd, full, sizeof full - 1, SEND_FLAGS | MSG_DONTWAIT);
            close(fd);
            continue;
        }
        struct client *c = calloc(1, sizeof *c);
        if (c == NULL || set_nonblocking(fd) != 0) {
            free(c);
            close(fd);
            continue;
        }
        c->fd = fd;
        snprintf(c->nick, sizeof c->nick, "guest%u", ++s->next_guest);
        s->clients[s->nclients++] = c;

        fprintf(stderr, "chatd: fd %d: %s connected (%zu online)\n", fd, c->nick, s->nclients);
        client_send(c, "* welcome, %s! commands: /nick /who /msg /quit", c->nick);
        broadcast(s, c, "* %s joined", c->nick);
    }
}

static void client_free(struct client *c) {
    close(c->fd);
    free(c->out);
    free(c);
}

void server_sweep(struct server *s) {
    /* Announcing a departure can mark more clients dead (slow ones), so keep
     * going until a full scan finds none. */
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

        fprintf(stderr, "chatd: fd %d: %s disconnected: %s\n", c->fd, c->nick, c->dead);
        client_flush(c); /* best effort: deliver "* bye" or "* line too long" */
        char nick[MAX_NICK + 1];
        snprintf(nick, sizeof nick, "%s", c->nick);
        client_free(c);

        broadcast(s, NULL, "* %s left", nick); /* c is no longer in the list */
    }
}

void server_shutdown(struct server *s, const char *message, int timeout_ms) {
    broadcast(s, NULL, "%s", message);

    struct timespec start;
    clock_gettime(CLOCK_MONOTONIC, &start);
    for (;;) {
        struct pollfd fds[MAX_CLIENTS];
        nfds_t n = 0;
        for (size_t i = 0; i < s->nclients; i++) {
            if (s->clients[i]->out_len > 0 && s->clients[i]->dead == NULL) {
                fds[n++] = (struct pollfd){.fd = s->clients[i]->fd, .events = POLLOUT};
            }
        }
        struct timespec now;
        clock_gettime(CLOCK_MONOTONIC, &now);
        long elapsed = (now.tv_sec - start.tv_sec) * 1000 + (now.tv_nsec - start.tv_nsec) / 1000000;
        if (n == 0 || elapsed >= timeout_ms) {
            break;
        }
        poll(fds, n, (int)(timeout_ms - elapsed));
        for (size_t i = 0; i < s->nclients; i++) {
            client_flush(s->clients[i]);
        }
    }

    for (size_t i = 0; i < s->nclients; i++) {
        client_free(s->clients[i]);
    }
    s->nclients = 0;
}

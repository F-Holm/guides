#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <netdb.h>
#include <netinet/in.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#include "proto.h"

#define MAX_KEYS 1024
#define MAX_KEY 64
#define MAX_VALUE 256
#define DEDUP_SLOTS 256

/* --- the store ---------------------------------------------------------------- */

struct entry {
    char key[MAX_KEY + 1];
    char value[MAX_VALUE + 1];
};

static struct entry store[MAX_KEYS];
static size_t nkeys;

static struct entry *find(const char *key) {
    for (size_t i = 0; i < nkeys; i++) {
        if (strcmp(store[i].key, key) == 0) {
            return &store[i];
        }
    }
    return NULL;
}

static struct entry *find_or_add(const char *key) {
    struct entry *e = find(key);
    if (e == NULL && nkeys < MAX_KEYS) {
        e = &store[nkeys++];
        snprintf(e->key, sizeof e->key, "%s", key);
        snprintf(e->value, sizeof e->value, "0");
    }
    return e;
}

static void respond(struct message *resp, uint8_t type, const char *text) {
    resp->type = type;
    resp->len = (size_t)snprintf(resp->payload, sizeof resp->payload, "%s", text);
}

static void execute(const struct message *req, struct message *resp) {
    char key[MAX_KEY + 1];
    const char *value = NULL;
    resp->id = req->id;

    if (req->type == MSG_PING) {
        respond(resp, MSG_OK, "PONG");
        return;
    }

    /* Split "key[ value]". */
    size_t klen = strcspn(req->payload, " ");
    if (klen == 0 || klen > MAX_KEY) {
        respond(resp, MSG_ERROR, "invalid key");
        return;
    }
    memcpy(key, req->payload, klen);
    key[klen] = '\0';
    if (req->payload[klen] == ' ') {
        value = req->payload + klen + 1;
    }

    struct entry *e;
    switch (req->type) {
    case MSG_GET:
        e = find(key);
        if (e == NULL) {
            respond(resp, MSG_NOT_FOUND, "not found");
        } else {
            respond(resp, MSG_OK, e->value);
        }
        break;
    case MSG_SET:
        if (value == NULL || strlen(value) > MAX_VALUE) {
            respond(resp, MSG_ERROR, "invalid value");
        } else if ((e = find_or_add(key)) == NULL) {
            respond(resp, MSG_ERROR, "store full");
        } else {
            snprintf(e->value, sizeof e->value, "%s", value);
            respond(resp, MSG_OK, e->value);
        }
        break;
    case MSG_INCR: {
        if ((e = find_or_add(key)) == NULL) {
            respond(resp, MSG_ERROR, "store full");
            break;
        }
        char *end;
        errno = 0;
        long long v = strtoll(e->value, &end, 10);
        if (*end != '\0' || errno == ERANGE || v == LLONG_MAX) {
            respond(resp, MSG_ERROR, "value is not an integer");
            break;
        }
        snprintf(e->value, sizeof e->value, "%lld", v + 1);
        respond(resp, MSG_OK, e->value);
        break;
    }
    default:
        respond(resp, MSG_ERROR, "unexpected message type");
    }
}

/* --- deduplication: replay responses to retransmitted requests --------------- */

struct dedup_slot {
    bool used;
    struct sockaddr_storage addr;
    socklen_t addrlen;
    uint32_t id;
    uint8_t response[PROTO_MAX_DATAGRAM];
    size_t response_len;
};

static struct dedup_slot dedup[DEDUP_SLOTS];
static size_t dedup_next; /* ring buffer: overwrite the oldest */

static struct dedup_slot *dedup_find(const struct sockaddr_storage *a, socklen_t alen, uint32_t id) {
    for (size_t i = 0; i < DEDUP_SLOTS; i++) {
        struct dedup_slot *s = &dedup[i];
        if (s->used && s->id == id && s->addrlen == alen && memcmp(&s->addr, a, alen) == 0) {
            return s;
        }
    }
    return NULL;
}

static void dedup_store(const struct sockaddr_storage *a, socklen_t alen, uint32_t id,
                        const uint8_t *resp, size_t len) {
    struct dedup_slot *s = &dedup[dedup_next];
    dedup_next = (dedup_next + 1) % DEDUP_SLOTS;
    s->used = true;
    memcpy(&s->addr, a, alen);
    s->addrlen = alen;
    s->id = id;
    memcpy(s->response, resp, len);
    s->response_len = len;
}

/* --- networking ----------------------------------------------------------------- */

static int udp_bind(const char *port) {
    struct addrinfo hints = {0};
    struct addrinfo *res;
    hints.ai_family = AF_INET6; /* dual stack: also receives IPv4 */
    hints.ai_socktype = SOCK_DGRAM;
    hints.ai_flags = AI_PASSIVE;
    int rc = getaddrinfo(NULL, port, &hints, &res);
    if (rc != 0) {
        fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(rc));
        return -1;
    }
    int fd = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    int zero = 0;
    if (fd >= 0) {
        setsockopt(fd, IPPROTO_IPV6, IPV6_V6ONLY, &zero, sizeof zero);
        if (bind(fd, res->ai_addr, res->ai_addrlen) != 0) {
            perror("bind");
            close(fd);
            fd = -1;
        }
    } else {
        perror("socket");
    }
    freeaddrinfo(res);
    return fd;
}

static bool lose(int loss_percent) {
    return loss_percent > 0 && rand() % 100 < loss_percent;
}

int main(int argc, char *argv[]) {
    int loss = 0;
    int argi = 1;
    if (argc == 4 && strcmp(argv[1], "-l") == 0) {
        loss = atoi(argv[2]);
        argi = 3;
    }
    if (argi != argc - 1 || loss < 0 || loss > 100) {
        fprintf(stderr, "usage: udpkv-server [-l LOSS%%] <port>\n");
        return EXIT_FAILURE;
    }

    int fd = udp_bind(argv[argi]);
    if (fd < 0) {
        return EXIT_FAILURE;
    }
    srand((unsigned)time(NULL) ^ (unsigned)getpid());
    fprintf(stderr, "udpkv-server: port %s, simulated loss %d%%\n", argv[argi], loss);

    unsigned long malformed = 0, duplicates = 0;
    for (;;) {
        uint8_t buf[PROTO_MAX_DATAGRAM + 1]; /* +1: detect oversized datagrams */
        struct sockaddr_storage peer;
        socklen_t plen = sizeof peer;
        ssize_t n = recvfrom(fd, buf, sizeof buf, 0, (struct sockaddr *)&peer, &plen);
        if (n < 0) {
            if (errno != EINTR) {
                perror("recvfrom");
            }
            continue;
        }
        if (lose(loss)) {
            continue; /* the request "got lost" on the way in */
        }

        struct message req;
        if (proto_decode(buf, (size_t)n, &req) != 0 || req.type >= MSG_OK) {
            fprintf(stderr, "udpkv-server: ignoring malformed datagram (%lu so far)\n", ++malformed);
            continue;
        }

        uint8_t out[PROTO_MAX_DATAGRAM];
        size_t out_len;
        struct dedup_slot *seen = dedup_find(&peer, plen, req.id);
        if (seen != NULL) {
            /* A retransmission: replay the response, do not execute again. */
            fprintf(stderr, "udpkv-server: replaying response to request %" PRIu32 " (%lu so far)\n",
                    req.id, ++duplicates);
            memcpy(out, seen->response, seen->response_len);
            out_len = seen->response_len;
        } else {
            struct message resp;
            execute(&req, &resp);
            out_len = proto_encode(&resp, out);
            dedup_store(&peer, plen, req.id, out, out_len);
        }

        if (lose(loss)) {
            continue; /* the response "got lost" on the way out */
        }
        if (sendto(fd, out, out_len, 0, (struct sockaddr *)&peer, plen) < 0) {
            perror("sendto");
        }
    }
}

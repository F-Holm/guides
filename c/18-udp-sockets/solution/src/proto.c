#include "proto.h"

#include <string.h>

static int known_type(uint8_t t) {
    return (t >= MSG_PING && t <= MSG_INCR) || (t >= MSG_OK && t <= MSG_ERROR);
}

size_t proto_encode(const struct message *m, uint8_t *buf) {
    if (m->len > PROTO_MAX_PAYLOAD) {
        return 0;
    }
    buf[0] = PROTO_VERSION;
    buf[1] = m->type;
    buf[2] = (uint8_t)(m->id >> 24); /* network byte order, written by hand */
    buf[3] = (uint8_t)(m->id >> 16);
    buf[4] = (uint8_t)(m->id >> 8);
    buf[5] = (uint8_t)m->id;
    memcpy(buf + PROTO_HEADER, m->payload, m->len);
    return PROTO_HEADER + m->len;
}

int proto_decode(const uint8_t *buf, size_t len, struct message *m) {
    if (len < PROTO_HEADER || len > PROTO_MAX_DATAGRAM || buf[0] != PROTO_VERSION ||
        !known_type(buf[1])) {
        return -1;
    }
    m->type = buf[1];
    m->id = (uint32_t)buf[2] << 24 | (uint32_t)buf[3] << 16 | (uint32_t)buf[4] << 8 | buf[5];
    m->len = len - PROTO_HEADER;
    memcpy(m->payload, buf + PROTO_HEADER, m->len);
    m->payload[m->len] = '\0';
    if (memchr(m->payload, '\0', m->len) != NULL) {
        return -1; /* payloads are text */
    }
    return 0;
}

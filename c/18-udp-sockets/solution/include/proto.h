#ifndef PROTO_H
#define PROTO_H

#include <stddef.h>
#include <stdint.h>

#define PROTO_VERSION 1
#define PROTO_HEADER 6
#define PROTO_MAX_PAYLOAD 1200
#define PROTO_MAX_DATAGRAM (PROTO_HEADER + PROTO_MAX_PAYLOAD)

enum msg_type {
    MSG_PING = 0x01,
    MSG_GET = 0x02,
    MSG_SET = 0x03,
    MSG_INCR = 0x04,
    MSG_OK = 0x81,
    MSG_NOT_FOUND = 0x82,
    MSG_ERROR = 0x83,
};

struct message {
    uint8_t type;
    uint32_t id;
    size_t len;
    char payload[PROTO_MAX_PAYLOAD + 1]; /* always null-terminated after decode */
};

/* Encodes into buf (PROTO_MAX_DATAGRAM bytes). Returns the datagram size, or 0
 * if the payload is too long. */
size_t proto_encode(const struct message *m, uint8_t *buf);

/* Decodes a datagram. Returns 0, or -1 if it is malformed. */
int proto_decode(const uint8_t *buf, size_t len, struct message *m);

#endif /* PROTO_H */

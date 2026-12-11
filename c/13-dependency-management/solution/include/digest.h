#ifndef DIGEST_H
#define DIGEST_H

#include <stdint.h>

#define DIGEST_SHA256_LEN 32

struct file_digest {
    uint64_t size;
    uint32_t crc32;
    unsigned char sha256[DIGEST_SHA256_LEN];
    uint64_t deflated; /* size after deflate level 9 */
};

/* Streams the file once, feeding zlib's crc32, an OpenSSL SHA-256 context and
 * a deflate stream. Returns 0, or -1 with an error printed to stderr. */
int digest_file(const char *path, struct file_digest *out);

#endif /* DIGEST_H */

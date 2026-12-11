#include "digest.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

#include <openssl/evp.h>
#include <zlib.h>

#define CHUNK 65536

/* Runs deflate over `in` (flushing if `finish`) and only counts the output. */
static int deflate_count(z_stream *zs, const unsigned char *in, size_t len, int finish,
                         uint64_t *total) {
    static unsigned char sink[CHUNK];
    zs->next_in = (unsigned char *)in; /* zlib's API is not const-correct */
    zs->avail_in = (uInt)len;
    int rc;
    do {
        zs->next_out = sink;
        zs->avail_out = sizeof sink;
        rc = deflate(zs, finish ? Z_FINISH : Z_NO_FLUSH);
        if (rc == Z_STREAM_ERROR) {
            return -1;
        }
        *total += sizeof sink - zs->avail_out;
    } while (zs->avail_out == 0);
    return (finish && rc != Z_STREAM_END) ? -1 : 0;
}

int digest_file(const char *path, struct file_digest *out) {
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        fprintf(stderr, "digest: %s: %s\n", path, strerror(errno));
        return -1;
    }

    int rc = -1;
    EVP_MD_CTX *md = EVP_MD_CTX_new();
    z_stream zs = {0};
    int zs_ready = 0;

    if (md == NULL || EVP_DigestInit_ex(md, EVP_sha256(), NULL) != 1) {
        fprintf(stderr, "digest: OpenSSL initialization failed\n");
        goto done;
    }
    if (deflateInit(&zs, 9) != Z_OK) {
        fprintf(stderr, "digest: zlib initialization failed\n");
        goto done;
    }
    zs_ready = 1;

    *out = (struct file_digest){0};
    uLong crc = crc32(0L, Z_NULL, 0);
    static unsigned char buf[CHUNK];
    size_t n;

    while ((n = fread(buf, 1, sizeof buf, f)) > 0) {
        crc = crc32(crc, buf, (uInt)n);
        if (EVP_DigestUpdate(md, buf, n) != 1 ||
            deflate_count(&zs, buf, n, 0, &out->deflated) != 0) {
            fprintf(stderr, "digest: %s: hashing or compression failed\n", path);
            goto done;
        }
        out->size += n;
    }
    if (ferror(f)) {
        fprintf(stderr, "digest: %s: read error\n", path);
        goto done;
    }

    unsigned int md_len = 0;
    if (deflate_count(&zs, NULL, 0, 1, &out->deflated) != 0 ||
        EVP_DigestFinal_ex(md, out->sha256, &md_len) != 1 || md_len != DIGEST_SHA256_LEN) {
        fprintf(stderr, "digest: %s: finalization failed\n", path);
        goto done;
    }
    out->crc32 = (uint32_t)crc;
    rc = 0;

done:
    if (zs_ready) {
        deflateEnd(&zs);
    }
    EVP_MD_CTX_free(md); /* accepts NULL */
    fclose(f);
    return rc;
}

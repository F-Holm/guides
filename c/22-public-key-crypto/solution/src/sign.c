#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <openssl/err.h>

#include "pk.h"

/* Ed25519 is one-shot, so the whole file must be in memory. */
static unsigned char *read_file(const char *path, long max, size_t *len) {
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        fprintf(stderr, "pk: %s: %s\n", path, strerror(errno));
        return NULL;
    }
    unsigned char *buf = NULL;
    long size = -1;
    if (fseek(f, 0, SEEK_END) == 0) {
        size = ftell(f);
    }
    if (size < 0 || size > max || fseek(f, 0, SEEK_SET) != 0) {
        fprintf(stderr, "pk: %s: unreadable or larger than %ld bytes\n", path, max);
    } else if ((buf = malloc((size_t)size + 1)) == NULL) { /* +1: malloc(0) may return NULL */
        fprintf(stderr, "pk: out of memory\n");
    } else if (fread(buf, 1, (size_t)size, f) != (size_t)size) {
        fprintf(stderr, "pk: %s: read error\n", path);
        free(buf);
        buf = NULL;
    } else {
        *len = (size_t)size;
    }
    fclose(f);
    return buf;
}

int pk_sign(EVP_PKEY *priv, const char *file, const char *sig_path) {
    size_t len;
    unsigned char *msg = read_file(file, PK_MAX_SIGN_FILE, &len);
    if (msg == NULL) {
        return -1;
    }
    int rc = -1;
    unsigned char sig[PK_SIG_LEN];
    size_t sig_len = sizeof sig;
    EVP_MD_CTX *ctx = EVP_MD_CTX_new();
    /* md = NULL: Ed25519 has its own built-in hashing (SHA-512). */
    if (ctx == NULL || EVP_DigestSignInit(ctx, NULL, NULL, NULL, priv) != 1 ||
        EVP_DigestSign(ctx, sig, &sig_len, msg, len) != 1) {
        fprintf(stderr, "pk: signing failed\n");
        ERR_print_errors_fp(stderr);
    } else {
        FILE *f = fopen(sig_path, "wb");
        if (f == NULL || fwrite(sig, 1, sig_len, f) != sig_len) {
            fprintf(stderr, "pk: %s: cannot write signature\n", sig_path);
        } else {
            rc = 0;
        }
        if (f != NULL && fclose(f) != 0) {
            rc = -1;
        }
    }
    EVP_MD_CTX_free(ctx);
    free(msg);
    return rc;
}

int pk_verify(EVP_PKEY *pub, const char *file, const char *sig_path) {
    size_t len, sig_len;
    unsigned char *sig = read_file(sig_path, 1024, &sig_len);
    if (sig == NULL) {
        return -1;
    }
    unsigned char *msg = read_file(file, PK_MAX_SIGN_FILE, &len);
    if (msg == NULL) {
        free(sig);
        return -1;
    }
    int result = -1;
    EVP_MD_CTX *ctx = EVP_MD_CTX_new();
    if (ctx == NULL || EVP_DigestVerifyInit(ctx, NULL, NULL, NULL, pub) != 1) {
        ERR_print_errors_fp(stderr);
    } else {
        /* 1 = valid; 0 = invalid; < 0 = malformed. Treat everything but 1 as invalid. */
        result = EVP_DigestVerify(ctx, sig, sig_len, msg, len) == 1;
        ERR_clear_error();
    }
    EVP_MD_CTX_free(ctx);
    free(msg);
    free(sig);
    return result;
}

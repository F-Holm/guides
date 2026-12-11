#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <openssl/core_names.h>
#include <openssl/crypto.h>
#include <openssl/err.h>
#include <openssl/kdf.h>
#include <openssl/rand.h>

#include "pk.h"

#define MAGIC "PKS1"
#define NONCE_LEN 12
#define TAG_LEN 16
#define HEADER_LEN (4 + PK_RAW_KEY_LEN + NONCE_LEN)
#define CHUNK 65536
#define INFO "pk-seal v1"

/* key = HKDF-SHA256(ikm = X25519(priv, peer), salt = eph_pub || rcpt_pub, info). */
static int derive_key(EVP_PKEY *priv, EVP_PKEY *peer, const unsigned char *eph_pub,
                      const unsigned char *rcpt_pub, unsigned char key[32]) {
    unsigned char shared[32];
    size_t shared_len = sizeof shared;
    unsigned char salt[2 * PK_RAW_KEY_LEN];
    memcpy(salt, eph_pub, PK_RAW_KEY_LEN);
    memcpy(salt + PK_RAW_KEY_LEN, rcpt_pub, PK_RAW_KEY_LEN);

    int rc = -1;
    EVP_PKEY_CTX *dctx = EVP_PKEY_CTX_new(priv, NULL);
    EVP_KDF *kdf = EVP_KDF_fetch(NULL, "HKDF", NULL);
    EVP_KDF_CTX *kctx = kdf ? EVP_KDF_CTX_new(kdf) : NULL;
    if (dctx == NULL || kctx == NULL || EVP_PKEY_derive_init(dctx) != 1 ||
        EVP_PKEY_derive_set_peer(dctx, peer) != 1 ||
        EVP_PKEY_derive(dctx, shared, &shared_len) != 1) {
        fprintf(stderr, "pk: key agreement failed\n");
        ERR_print_errors_fp(stderr);
        goto out;
    }
    OSSL_PARAM params[] = {
        OSSL_PARAM_construct_utf8_string(OSSL_KDF_PARAM_DIGEST, "SHA256", 0),
        OSSL_PARAM_construct_octet_string(OSSL_KDF_PARAM_KEY, shared, shared_len),
        OSSL_PARAM_construct_octet_string(OSSL_KDF_PARAM_SALT, salt, sizeof salt),
        OSSL_PARAM_construct_octet_string(OSSL_KDF_PARAM_INFO, (void *)INFO, strlen(INFO)),
        OSSL_PARAM_construct_end(),
    };
    if (EVP_KDF_derive(kctx, key, 32, params) != 1) {
        fprintf(stderr, "pk: HKDF failed\n");
        ERR_print_errors_fp(stderr);
        goto out;
    }
    rc = 0;
out:
    OPENSSL_cleanse(shared, sizeof shared);
    EVP_KDF_CTX_free(kctx);
    EVP_KDF_free(kdf);
    EVP_PKEY_CTX_free(dctx);
    return rc;
}

static int raw_public(const EVP_PKEY *key, unsigned char out[PK_RAW_KEY_LEN]) {
    size_t len = PK_RAW_KEY_LEN;
    return EVP_PKEY_get_raw_public_key(key, out, &len) == 1 && len == PK_RAW_KEY_LEN ? 0 : -1;
}

int pk_seal(EVP_PKEY *rcpt, const char *in_path, const char *out_path) {
    int rc = -1;
    unsigned char key[32];
    unsigned char header[HEADER_LEN];
    unsigned char rcpt_pub[PK_RAW_KEY_LEN];
    unsigned char *eph_pub = header + 4;
    unsigned char *nonce = eph_pub + PK_RAW_KEY_LEN;
    EVP_PKEY *eph = NULL;
    EVP_CIPHER_CTX *ctx = NULL;
    FILE *out = NULL;
    FILE *in = fopen(in_path, "rb");
    if (in == NULL) {
        fprintf(stderr, "pk: %s: %s\n", in_path, strerror(errno));
        return -1;
    }

    memcpy(header, MAGIC, 4);
    eph = EVP_PKEY_Q_keygen(NULL, NULL, "X25519"); /* used for this file only */
    if (eph == NULL || raw_public(eph, eph_pub) != 0 || raw_public(rcpt, rcpt_pub) != 0 ||
        RAND_bytes(nonce, NONCE_LEN) != 1 || derive_key(eph, rcpt, eph_pub, rcpt_pub, key) != 0) {
        ERR_print_errors_fp(stderr);
        goto out;
    }

    int len;
    ctx = EVP_CIPHER_CTX_new();
    out = fopen(out_path, "wb");
    if (out == NULL) {
        fprintf(stderr, "pk: %s: %s\n", out_path, strerror(errno));
        goto out;
    }
    if (ctx == NULL || EVP_EncryptInit_ex(ctx, EVP_aes_256_gcm(), NULL, key, nonce) != 1 ||
        EVP_EncryptUpdate(ctx, NULL, &len, header, HEADER_LEN) != 1 ||
        fwrite(header, 1, HEADER_LEN, out) != HEADER_LEN) {
        ERR_print_errors_fp(stderr);
        goto out;
    }

    unsigned char buf[CHUNK], ct[CHUNK + 16], tag[TAG_LEN];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, in)) > 0) {
        if (EVP_EncryptUpdate(ctx, ct, &len, buf, (int)n) != 1 ||
            fwrite(ct, 1, (size_t)len, out) != (size_t)len) {
            fprintf(stderr, "pk: encryption or write failed\n");
            goto out;
        }
    }
    if (ferror(in) || EVP_EncryptFinal_ex(ctx, ct, &len) != 1 ||
        EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_GET_TAG, TAG_LEN, tag) != 1 ||
        fwrite(tag, 1, TAG_LEN, out) != TAG_LEN) {
        fprintf(stderr, "pk: encryption failed\n");
        goto out;
    }
    rc = 0;

out:
    OPENSSL_cleanse(key, sizeof key);
    EVP_CIPHER_CTX_free(ctx);
    EVP_PKEY_free(eph); /* the ephemeral private key is gone for good */
    if (out != NULL && fclose(out) != 0) {
        rc = -1;
    }
    if (rc != 0 && out != NULL) {
        unlink(out_path);
    }
    fclose(in);
    return rc;
}

int pk_open(EVP_PKEY *priv, const char *in_path, const char *out_path) {
    int rc = -1;
    unsigned char key[32];
    unsigned char header[HEADER_LEN];
    unsigned char rcpt_pub[PK_RAW_KEY_LEN];
    EVP_PKEY *eph = NULL;
    EVP_CIPHER_CTX *ctx = NULL;
    FILE *out = NULL;
    char tmp[4096] = "";
    FILE *in = fopen(in_path, "rb");
    if (in == NULL) {
        fprintf(stderr, "pk: %s: %s\n", in_path, strerror(errno));
        return -1;
    }

    struct stat st;
    if (fstat(fileno(in), &st) != 0 || st.st_size < HEADER_LEN + TAG_LEN ||
        fread(header, 1, HEADER_LEN, in) != HEADER_LEN || memcmp(header, MAGIC, 4) != 0) {
        fprintf(stderr, "pk: %s: not a sealed file\n", in_path);
        goto out;
    }
    const unsigned char *eph_pub = header + 4;
    const unsigned char *nonce = eph_pub + PK_RAW_KEY_LEN;
    eph = EVP_PKEY_new_raw_public_key(EVP_PKEY_X25519, NULL, eph_pub, PK_RAW_KEY_LEN);
    if (eph == NULL || raw_public(priv, rcpt_pub) != 0 ||
        derive_key(priv, eph, eph_pub, rcpt_pub, key) != 0) {
        goto out;
    }

    int len;
    ctx = EVP_CIPHER_CTX_new();
    if (ctx == NULL || EVP_DecryptInit_ex(ctx, EVP_aes_256_gcm(), NULL, key, nonce) != 1 ||
        EVP_DecryptUpdate(ctx, NULL, &len, header, HEADER_LEN) != 1) {
        ERR_print_errors_fp(stderr);
        goto out;
    }
    snprintf(tmp, sizeof tmp, "%s.tmp", out_path);
    out = fopen(tmp, "wb");
    if (out == NULL) {
        fprintf(stderr, "pk: %s: %s\n", tmp, strerror(errno));
        tmp[0] = '\0';
        goto out;
    }

    unsigned char buf[CHUNK], pt[CHUNK + 16], tag[TAG_LEN];
    long long remaining = (long long)st.st_size - HEADER_LEN - TAG_LEN;
    while (remaining > 0) {
        size_t want = remaining < CHUNK ? (size_t)remaining : CHUNK;
        if (fread(buf, 1, want, in) != want || EVP_DecryptUpdate(ctx, pt, &len, buf, (int)want) != 1 ||
            fwrite(pt, 1, (size_t)len, out) != (size_t)len) {
            fprintf(stderr, "pk: decryption I/O failed\n");
            goto out;
        }
        remaining -= (long long)want;
    }
    OPENSSL_cleanse(pt, sizeof pt);
    if (fread(tag, 1, TAG_LEN, in) != TAG_LEN ||
        EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_TAG, TAG_LEN, tag) != 1) {
        goto out;
    }
    if (EVP_DecryptFinal_ex(ctx, pt, &len) <= 0) {
        fprintf(stderr, "pk: authentication failed (wrong key or modified file)\n");
        ERR_clear_error();
        rc = -2;
        goto out;
    }
    int close_rc = fclose(out);
    out = NULL;
    if (close_rc != 0 || rename(tmp, out_path) != 0) {
        fprintf(stderr, "pk: cannot finish writing %s\n", out_path);
        goto out;
    }
    rc = 0;

out:
    OPENSSL_cleanse(key, sizeof key);
    EVP_CIPHER_CTX_free(ctx);
    EVP_PKEY_free(eph);
    if (out != NULL) {
        fclose(out);
    }
    if (rc != 0 && tmp[0] != '\0') {
        unlink(tmp); /* no unauthenticated plaintext left behind */
    }
    fclose(in);
    return rc;
}

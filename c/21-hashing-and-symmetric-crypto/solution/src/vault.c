#include "vault.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <openssl/core_names.h>
#include <openssl/crypto.h>
#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/rand.h>

#define CHUNK 65536
#define MAGIC "VLT1"

static int ossl_fail(const char *what) {
    fprintf(stderr, "vault: %s failed\n", what);
    ERR_print_errors_fp(stderr);
    return VAULT_ERROR;
}

static FILE *open_or_complain(const char *path, const char *mode) {
    FILE *f = fopen(path, mode);
    if (f == NULL) {
        fprintf(stderr, "vault: %s: %s\n", path, strerror(errno));
    }
    return f;
}

/* --- hashing and MACs ----------------------------------------------------------- */

int vault_sha256_file(const char *path, unsigned char out[VAULT_DIGEST_LEN]) {
    FILE *f = open_or_complain(path, "rb");
    if (f == NULL) {
        return VAULT_ERROR;
    }
    int rc = VAULT_ERROR;
    EVP_MD_CTX *ctx = EVP_MD_CTX_new();
    if (ctx == NULL || EVP_DigestInit_ex(ctx, EVP_sha256(), NULL) != 1) {
        ossl_fail("digest init");
        goto out;
    }
    unsigned char buf[CHUNK];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) {
        if (EVP_DigestUpdate(ctx, buf, n) != 1) {
            ossl_fail("digest update");
            goto out;
        }
    }
    unsigned int len;
    if (ferror(f)) {
        fprintf(stderr, "vault: %s: read error\n", path);
    } else if (EVP_DigestFinal_ex(ctx, out, &len) != 1) {
        ossl_fail("digest final");
    } else {
        rc = VAULT_OK;
    }
out:
    EVP_MD_CTX_free(ctx);
    fclose(f);
    return rc;
}

int vault_hmac_file(const unsigned char *key, size_t key_len, const char *path,
                    unsigned char out[VAULT_DIGEST_LEN]) {
    FILE *f = open_or_complain(path, "rb");
    if (f == NULL) {
        return VAULT_ERROR;
    }
    int rc = VAULT_ERROR;
    EVP_MAC *mac = EVP_MAC_fetch(NULL, "HMAC", NULL);
    EVP_MAC_CTX *ctx = mac ? EVP_MAC_CTX_new(mac) : NULL;
    OSSL_PARAM params[] = {
        OSSL_PARAM_construct_utf8_string(OSSL_MAC_PARAM_DIGEST, "SHA256", 0),
        OSSL_PARAM_construct_end(),
    };
    if (ctx == NULL || EVP_MAC_init(ctx, key, key_len, params) != 1) {
        ossl_fail("HMAC init");
        goto out;
    }
    unsigned char buf[CHUNK];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) {
        if (EVP_MAC_update(ctx, buf, n) != 1) {
            ossl_fail("HMAC update");
            goto out;
        }
    }
    size_t len;
    if (ferror(f)) {
        fprintf(stderr, "vault: %s: read error\n", path);
    } else if (EVP_MAC_final(ctx, out, &len, VAULT_DIGEST_LEN) != 1) {
        ossl_fail("HMAC final");
    } else {
        rc = VAULT_OK;
    }
out:
    EVP_MAC_CTX_free(ctx);
    EVP_MAC_free(mac);
    fclose(f);
    return rc;
}

/* --- key derivation ---------------------------------------------------------------- */

int vault_derive_key(const char *password, const unsigned char *salt, size_t salt_len,
                     uint32_t iterations, unsigned char key[VAULT_KEY_LEN]) {
    if (PKCS5_PBKDF2_HMAC(password, (int)strlen(password), salt, (int)salt_len, (int)iterations,
                          EVP_sha256(), VAULT_KEY_LEN, key) != 1) {
        return ossl_fail("PBKDF2");
    }
    return VAULT_OK;
}

/* --- encryption ---------------------------------------------------------------------- */

static void put_u32be(unsigned char *p, uint32_t v) {
    p[0] = (unsigned char)(v >> 24);
    p[1] = (unsigned char)(v >> 16);
    p[2] = (unsigned char)(v >> 8);
    p[3] = (unsigned char)v;
}

static uint32_t get_u32be(const unsigned char *p) {
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

int vault_encrypt(const char *in_path, const char *out_path, const char *password) {
    int rc = VAULT_ERROR;
    unsigned char key[VAULT_KEY_LEN];
    unsigned char header[VAULT_HEADER_LEN];
    unsigned char *salt = header + 8;
    unsigned char *nonce = salt + VAULT_SALT_LEN;
    EVP_CIPHER_CTX *ctx = NULL;
    FILE *out = NULL;
    FILE *in = open_or_complain(in_path, "rb");
    if (in == NULL) {
        return VAULT_ERROR;
    }

    memcpy(header, MAGIC, 4);
    put_u32be(header + 4, VAULT_ITERATIONS);
    if (RAND_bytes(salt, VAULT_SALT_LEN) != 1 || RAND_bytes(nonce, VAULT_NONCE_LEN) != 1) {
        ossl_fail("RAND_bytes");
        goto out;
    }
    if (vault_derive_key(password, salt, VAULT_SALT_LEN, VAULT_ITERATIONS, key) != VAULT_OK) {
        goto out;
    }

    int len;
    ctx = EVP_CIPHER_CTX_new();
    if (ctx == NULL || EVP_EncryptInit_ex(ctx, EVP_aes_256_gcm(), NULL, key, nonce) != 1 ||
        EVP_EncryptUpdate(ctx, NULL, &len, header, sizeof header) != 1) { /* header = AAD */
        ossl_fail("encrypt init");
        goto out;
    }

    out = open_or_complain(out_path, "wb");
    if (out == NULL || fwrite(header, 1, sizeof header, out) != sizeof header) {
        goto out;
    }

    unsigned char buf[CHUNK];
    unsigned char ct[CHUNK + 16];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, in)) > 0) {
        if (EVP_EncryptUpdate(ctx, ct, &len, buf, (int)n) != 1) {
            ossl_fail("encrypt update");
            goto out;
        }
        if (fwrite(ct, 1, (size_t)len, out) != (size_t)len) {
            fprintf(stderr, "vault: %s: write error\n", out_path);
            goto out;
        }
    }
    OPENSSL_cleanse(buf, sizeof buf);

    unsigned char tag[VAULT_TAG_LEN];
    if (ferror(in)) {
        fprintf(stderr, "vault: %s: read error\n", in_path);
    } else if (EVP_EncryptFinal_ex(ctx, ct, &len) != 1 ||
               EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_GET_TAG, VAULT_TAG_LEN, tag) != 1) {
        ossl_fail("encrypt final");
    } else if (fwrite(ct, 1, (size_t)len, out) != (size_t)len || fwrite(tag, 1, sizeof tag, out) != sizeof tag) {
        fprintf(stderr, "vault: %s: write error\n", out_path);
    } else {
        rc = VAULT_OK;
    }

out:
    OPENSSL_cleanse(key, sizeof key);
    EVP_CIPHER_CTX_free(ctx);
    if (out != NULL && fclose(out) != 0) {
        rc = VAULT_ERROR;
    }
    if (rc != VAULT_OK && out != NULL) {
        unlink(out_path);
    }
    fclose(in);
    return rc;
}

int vault_decrypt(const char *in_path, const char *out_path, const char *password) {
    int rc = VAULT_ERROR;
    unsigned char key[VAULT_KEY_LEN];
    unsigned char header[VAULT_HEADER_LEN];
    EVP_CIPHER_CTX *ctx = NULL;
    FILE *out = NULL;
    char tmp_path[4096] = "";
    FILE *in = open_or_complain(in_path, "rb");
    if (in == NULL) {
        return VAULT_ERROR;
    }

    struct stat st;
    if (fstat(fileno(in), &st) != 0 || st.st_size < VAULT_HEADER_LEN + VAULT_TAG_LEN ||
        fread(header, 1, sizeof header, in) != sizeof header || memcmp(header, MAGIC, 4) != 0) {
        fprintf(stderr, "vault: %s: not a vault file\n", in_path);
        goto out;
    }
    uint32_t iterations = get_u32be(header + 4);
    if (iterations < VAULT_MIN_ITERATIONS || iterations > VAULT_MAX_ITERATIONS) {
        fprintf(stderr, "vault: %s: unreasonable iteration count %u\n", in_path, (unsigned)iterations);
        goto out;
    }
    const unsigned char *salt = header + 8;
    const unsigned char *nonce = salt + VAULT_SALT_LEN;
    if (vault_derive_key(password, salt, VAULT_SALT_LEN, iterations, key) != VAULT_OK) {
        goto out;
    }

    int len;
    ctx = EVP_CIPHER_CTX_new();
    if (ctx == NULL || EVP_DecryptInit_ex(ctx, EVP_aes_256_gcm(), NULL, key, nonce) != 1 ||
        EVP_DecryptUpdate(ctx, NULL, &len, header, sizeof header) != 1) {
        ossl_fail("decrypt init");
        goto out;
    }

    /* Plaintext goes to a temporary file until the tag has been verified. */
    if ((size_t)snprintf(tmp_path, sizeof tmp_path, "%s.tmp", out_path) >= sizeof tmp_path) {
        fprintf(stderr, "vault: output path too long\n");
        goto out;
    }
    out = open_or_complain(tmp_path, "wb");
    if (out == NULL) {
        goto out;
    }

    unsigned char buf[CHUNK];
    unsigned char pt[CHUNK + 16];
    long long remaining = (long long)st.st_size - VAULT_HEADER_LEN - VAULT_TAG_LEN;
    while (remaining > 0) {
        size_t want = remaining < (long long)sizeof buf ? (size_t)remaining : sizeof buf;
        if (fread(buf, 1, want, in) != want) {
            fprintf(stderr, "vault: %s: read error\n", in_path);
            goto out;
        }
        if (EVP_DecryptUpdate(ctx, pt, &len, buf, (int)want) != 1) {
            ossl_fail("decrypt update");
            goto out;
        }
        if (fwrite(pt, 1, (size_t)len, out) != (size_t)len) {
            fprintf(stderr, "vault: %s: write error\n", tmp_path);
            goto out;
        }
        remaining -= (long long)want;
    }
    OPENSSL_cleanse(pt, sizeof pt);

    unsigned char tag[VAULT_TAG_LEN];
    if (fread(tag, 1, sizeof tag, in) != sizeof tag ||
        EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_TAG, VAULT_TAG_LEN, tag) != 1) {
        fprintf(stderr, "vault: %s: cannot read the tag\n", in_path);
        goto out;
    }
    if (EVP_DecryptFinal_ex(ctx, pt, &len) <= 0) {
        fprintf(stderr, "vault: authentication failed (wrong password or modified file)\n");
        ERR_clear_error();
        rc = VAULT_AUTH_FAILED;
        goto out;
    }

    if (fflush(out) != 0 || fsync(fileno(out)) != 0 || fclose(out) != 0) {
        out = NULL;
        fprintf(stderr, "vault: %s: write error\n", tmp_path);
        goto out;
    }
    out = NULL;
    if (rename(tmp_path, out_path) != 0) {
        fprintf(stderr, "vault: rename: %s\n", strerror(errno));
        goto out;
    }
    rc = VAULT_OK;

out:
    OPENSSL_cleanse(key, sizeof key);
    EVP_CIPHER_CTX_free(ctx);
    if (out != NULL) {
        fclose(out);
    }
    if (rc != VAULT_OK && tmp_path[0] != '\0') {
        unlink(tmp_path); /* never leave unauthenticated plaintext behind */
    }
    fclose(in);
    return rc;
}

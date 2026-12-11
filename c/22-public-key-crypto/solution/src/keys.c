#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include <openssl/err.h>
#include <openssl/pem.h>

#include "pk.h"

static const char *type_name(int type) {
    return type == EVP_PKEY_ED25519 ? "Ed25519" : type == EVP_PKEY_X25519 ? "X25519" : "unknown";
}

static int check_type(EVP_PKEY *key, int expected, const char *path) {
    if (EVP_PKEY_get_id(key) != expected) {
        fprintf(stderr, "pk: %s is not an %s key\n", path, type_name(expected));
        return -1;
    }
    return 0;
}

int pk_keygen(const char *type, const char *priv_path, const char *pub_path) {
    EVP_PKEY *key = EVP_PKEY_Q_keygen(NULL, NULL, type);
    if (key == NULL) {
        fprintf(stderr, "pk: key generation failed\n");
        ERR_print_errors_fp(stderr);
        return -1;
    }

    int rc = -1;
    mode_t old_mask = umask(077); /* the private key file is created rw------- */
    FILE *priv = fopen(priv_path, "w");
    umask(old_mask);
    FILE *pub = priv ? fopen(pub_path, "w") : NULL;
    if (priv == NULL || pub == NULL) {
        fprintf(stderr, "pk: %s: %s\n", priv ? pub_path : priv_path, strerror(errno));
    } else if (PEM_write_PrivateKey(priv, key, NULL, NULL, 0, NULL, NULL) != 1 ||
               PEM_write_PUBKEY(pub, key) != 1) {
        ERR_print_errors_fp(stderr);
    } else {
        char fp[80];
        if (pk_fingerprint(key, fp, sizeof fp) == 0) {
            printf("fingerprint: %s\n", fp);
        }
        rc = 0;
    }
    if (priv != NULL && fclose(priv) != 0) {
        rc = -1;
    }
    if (pub != NULL && fclose(pub) != 0) {
        rc = -1;
    }
    EVP_PKEY_free(key);
    return rc;
}

static EVP_PKEY *load(const char *path, int expected_type, int is_private) {
    FILE *f = fopen(path, "r");
    if (f == NULL) {
        fprintf(stderr, "pk: %s: %s\n", path, strerror(errno));
        return NULL;
    }
    EVP_PKEY *key = is_private ? PEM_read_PrivateKey(f, NULL, NULL, NULL)
                               : PEM_read_PUBKEY(f, NULL, NULL, NULL);
    fclose(f);
    if (key == NULL) {
        fprintf(stderr, "pk: %s: not a PEM %s key\n", path, is_private ? "private" : "public");
        ERR_clear_error();
        return NULL;
    }
    if (check_type(key, expected_type, path) != 0) {
        EVP_PKEY_free(key);
        return NULL;
    }
    return key;
}

EVP_PKEY *pk_load_private(const char *path, int expected_type) {
    return load(path, expected_type, 1);
}

EVP_PKEY *pk_load_public(const char *path, int expected_type) {
    return load(path, expected_type, 0);
}

int pk_fingerprint(const EVP_PKEY *key, char *out, size_t out_len) {
    unsigned char raw[PK_RAW_KEY_LEN];
    size_t raw_len = sizeof raw;
    unsigned char md[32];
    unsigned int md_len;
    if (EVP_PKEY_get_raw_public_key(key, raw, &raw_len) != 1 ||
        EVP_Digest(raw, raw_len, md, &md_len, EVP_sha256(), NULL) != 1 || out_len < 72) {
        ERR_print_errors_fp(stderr);
        return -1;
    }
    char *p = out;
    for (unsigned i = 0; i < md_len; i++) {
        p += sprintf(p, "%02x%s", md[i], (i % 4 == 3 && i + 1 < md_len) ? ":" : "");
    }
    return 0;
}

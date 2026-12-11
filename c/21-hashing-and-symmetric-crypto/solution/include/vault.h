#ifndef VAULT_H
#define VAULT_H

#include <stddef.h>
#include <stdint.h>

#define VAULT_DIGEST_LEN 32
#define VAULT_KEY_LEN 32
#define VAULT_SALT_LEN 16
#define VAULT_NONCE_LEN 12
#define VAULT_TAG_LEN 16
#define VAULT_HEADER_LEN (4 + 4 + VAULT_SALT_LEN + VAULT_NONCE_LEN)
#define VAULT_ITERATIONS 600000u
#define VAULT_MIN_ITERATIONS 1000u
#define VAULT_MAX_ITERATIONS 10000000u

enum { VAULT_OK = 0, VAULT_ERROR = -1, VAULT_AUTH_FAILED = -2 };

/* All functions return VAULT_OK or a negative value after printing an error. */
int vault_sha256_file(const char *path, unsigned char out[VAULT_DIGEST_LEN]);
int vault_hmac_file(const unsigned char *key, size_t key_len, const char *path,
                    unsigned char out[VAULT_DIGEST_LEN]);
int vault_derive_key(const char *password, const unsigned char *salt, size_t salt_len,
                     uint32_t iterations, unsigned char key[VAULT_KEY_LEN]);
int vault_encrypt(const char *in_path, const char *out_path, const char *password);
int vault_decrypt(const char *in_path, const char *out_path, const char *password);

#endif /* VAULT_H */

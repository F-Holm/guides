#ifndef PK_H
#define PK_H

#include <stddef.h>

#include <openssl/evp.h>

#define PK_RAW_KEY_LEN 32
#define PK_SIG_LEN 64
#define PK_MAX_SIGN_FILE (64L * 1024 * 1024)

/* Keys. "type" is "ED25519" or "X25519". Each returns 0, or -1 after printing an error. */
int pk_keygen(const char *type, const char *priv_path, const char *pub_path);
EVP_PKEY *pk_load_private(const char *path, int expected_type); /* EVP_PKEY_ED25519/X25519 */
EVP_PKEY *pk_load_public(const char *path, int expected_type);
int pk_fingerprint(const EVP_PKEY *key, char *out, size_t out_len); /* "xxxxxxxx:..." */

/* Ed25519 signatures over a whole file. pk_verify returns 1 valid, 0 invalid, -1 error. */
int pk_sign(EVP_PKEY *priv, const char *file, const char *sig_path);
int pk_verify(EVP_PKEY *pub, const char *file, const char *sig_path);

/* X25519 + HKDF-SHA256 + AES-256-GCM sealed files. pk_open returns -2 when
 * authentication fails. */
int pk_seal(EVP_PKEY *recipient_pub, const char *in, const char *out);
int pk_open(EVP_PKEY *recipient_priv, const char *in, const char *out);

#endif /* PK_H */

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

#include <openssl/crypto.h>

#include "vault.h"

#define MAX_KEY_FILE (1024 * 1024)
#define MAX_PASSWORD 1024

static void print_hex(const unsigned char *b, size_t n) {
    for (size_t i = 0; i < n; i++) {
        printf("%02x", b[i]);
    }
}

static int parse_hex(const char *hex, unsigned char *out, size_t max, size_t *len) {
    size_t n = strlen(hex);
    if (n % 2 != 0 || n / 2 > max) {
        return -1;
    }
    for (size_t i = 0; i < n / 2; i++) {
        unsigned v;
        if (sscanf(hex + 2 * i, "%2x", &v) != 1) {
            return -1;
        }
        out[i] = (unsigned char)v;
    }
    *len = n / 2;
    return 0;
}

/* Reads a whole (small) file; the caller cleanses and frees it. */
static unsigned char *read_key_file(const char *path, size_t *len) {
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        fprintf(stderr, "vault: %s: %s\n", path, strerror(errno));
        return NULL;
    }
    unsigned char *buf = malloc(MAX_KEY_FILE);
    size_t n = buf ? fread(buf, 1, MAX_KEY_FILE, f) : 0;
    int too_big = buf && getc(f) != EOF;
    fclose(f);
    if (buf == NULL || n == 0 || too_big) {
        fprintf(stderr, "vault: %s: key file must be 1 byte to 1 MiB\n", path);
        free(buf);
        return NULL;
    }
    *len = n;
    return buf;
}

/* VAULT_PASSWORD, or the terminal with echo off. Never argv: ps shows it. */
static int get_password(char *pw, size_t size) {
    const char *env = getenv("VAULT_PASSWORD");
    if (env != NULL) {
        if (strlen(env) >= size) {
            return -1;
        }
        memcpy(pw, env, strlen(env) + 1);
        return 0;
    }

    FILE *tty = fopen("/dev/tty", "r+");
    if (tty == NULL) {
        fprintf(stderr, "vault: no terminal; set VAULT_PASSWORD\n");
        return -1;
    }
    struct termios old, noecho;
    tcgetattr(fileno(tty), &old);
    noecho = old;
    noecho.c_lflag &= ~(tcflag_t)ECHO;
    fputs("Password: ", tty);
    fflush(tty);
    tcsetattr(fileno(tty), TCSAFLUSH, &noecho);
    char *ok = fgets(pw, (int)size, tty);
    tcsetattr(fileno(tty), TCSAFLUSH, &old); /* always restore the terminal */
    fputc('\n', tty);
    fclose(tty);
    if (ok == NULL) {
        return -1;
    }
    pw[strcspn(pw, "\r\n")] = '\0';
    return 0;
}

static int usage(void) {
    fprintf(stderr, "usage: vault hash <file>\n"
                    "       vault hmac <keyfile> <file>\n"
                    "       vault verify <keyfile> <file> <hex-mac>\n"
                    "       vault encrypt <in> <out>\n"
                    "       vault decrypt <in> <out>\n");
    return EXIT_FAILURE;
}

int main(int argc, char *argv[]) {
    if (argc < 3) {
        return usage();
    }
    const char *cmd = argv[1];
    unsigned char digest[VAULT_DIGEST_LEN];

    if (strcmp(cmd, "hash") == 0 && argc == 3) {
        if (vault_sha256_file(argv[2], digest) != VAULT_OK) {
            return EXIT_FAILURE;
        }
        print_hex(digest, sizeof digest);
        printf("  %s\n", argv[2]);
        return EXIT_SUCCESS;
    }

    if ((strcmp(cmd, "hmac") == 0 && argc == 4) || (strcmp(cmd, "verify") == 0 && argc == 5)) {
        size_t key_len;
        unsigned char *key = read_key_file(argv[2], &key_len);
        if (key == NULL) {
            return EXIT_FAILURE;
        }
        int rc = vault_hmac_file(key, key_len, argv[3], digest);
        OPENSSL_cleanse(key, key_len);
        free(key);
        if (rc != VAULT_OK) {
            return EXIT_FAILURE;
        }
        if (argc == 4) {
            print_hex(digest, sizeof digest);
            printf("  %s\n", argv[3]);
            return EXIT_SUCCESS;
        }
        unsigned char expected[VAULT_DIGEST_LEN];
        size_t elen;
        int ok = parse_hex(argv[4], expected, sizeof expected, &elen) == 0 &&
                 elen == sizeof expected &&
                 CRYPTO_memcmp(expected, digest, sizeof digest) == 0; /* constant time */
        puts(ok ? "OK" : "MISMATCH");
        return ok ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    /* Testing aid: compare PBKDF2 with `openssl kdf`. Takes the password on the
     * command line, so never use it with a real password. */
    if (strcmp(cmd, "kdf") == 0 && argc == 5) {
        unsigned char salt[64];
        size_t salt_len;
        unsigned char key[VAULT_KEY_LEN];
        if (parse_hex(argv[3], salt, sizeof salt, &salt_len) != 0 ||
            vault_derive_key(argv[2], salt, salt_len, (uint32_t)strtoul(argv[4], NULL, 10), key) != VAULT_OK) {
            return EXIT_FAILURE;
        }
        print_hex(key, sizeof key);
        putchar('\n');
        return EXIT_SUCCESS;
    }

    if ((strcmp(cmd, "encrypt") == 0 || strcmp(cmd, "decrypt") == 0) && argc == 4) {
        char pw[MAX_PASSWORD];
        if (get_password(pw, sizeof pw) != 0) {
            return EXIT_FAILURE;
        }
        int rc = cmd[0] == 'e' ? vault_encrypt(argv[2], argv[3], pw) : vault_decrypt(argv[2], argv[3], pw);
        OPENSSL_cleanse(pw, sizeof pw);
        return rc == VAULT_OK ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    return usage();
}

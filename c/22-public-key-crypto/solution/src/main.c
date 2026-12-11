#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pk.h"

static int usage(void) {
    fprintf(stderr, "usage: pk keygen <ed25519|x25519> <private.pem> <public.pem>\n"
                    "       pk fingerprint <public.pem>\n"
                    "       pk sign <ed25519-private.pem> <file> <sig>\n"
                    "       pk verify <ed25519-public.pem> <file> <sig>\n"
                    "       pk seal <x25519-public.pem> <in> <out>\n"
                    "       pk open <x25519-private.pem> <in> <out>\n");
    return EXIT_FAILURE;
}

int main(int argc, char *argv[]) {
    if (argc < 3) {
        return usage();
    }
    const char *cmd = argv[1];

    if (strcmp(cmd, "keygen") == 0 && argc == 5) {
        const char *type = strcmp(argv[2], "ed25519") == 0  ? "ED25519"
                           : strcmp(argv[2], "x25519") == 0 ? "X25519"
                                                            : NULL;
        if (type == NULL) {
            return usage();
        }
        return pk_keygen(type, argv[3], argv[4]) == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    if (strcmp(cmd, "fingerprint") == 0 && argc == 3) {
        EVP_PKEY *key = pk_load_public(argv[2], EVP_PKEY_ED25519);
        if (key == NULL) {
            key = pk_load_public(argv[2], EVP_PKEY_X25519);
        }
        char fp[80];
        int ok = key != NULL && pk_fingerprint(key, fp, sizeof fp) == 0;
        if (ok) {
            puts(fp);
        }
        EVP_PKEY_free(key);
        return ok ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    if (argc != 5) {
        return usage();
    }
    int rc;
    EVP_PKEY *key;
    if (strcmp(cmd, "sign") == 0) {
        key = pk_load_private(argv[2], EVP_PKEY_ED25519);
        rc = key ? pk_sign(key, argv[3], argv[4]) : -1;
    } else if (strcmp(cmd, "verify") == 0) {
        key = pk_load_public(argv[2], EVP_PKEY_ED25519);
        int v = key ? pk_verify(key, argv[3], argv[4]) : -1;
        if (v >= 0) {
            puts(v == 1 ? "signature OK" : "signature INVALID");
        }
        rc = v == 1 ? 0 : -1;
    } else if (strcmp(cmd, "seal") == 0) {
        key = pk_load_public(argv[2], EVP_PKEY_X25519);
        rc = key ? pk_seal(key, argv[3], argv[4]) : -1;
    } else if (strcmp(cmd, "open") == 0) {
        key = pk_load_private(argv[2], EVP_PKEY_X25519);
        rc = key ? pk_open(key, argv[3], argv[4]) : -1;
    } else {
        return usage();
    }
    EVP_PKEY_free(key);
    return rc == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}

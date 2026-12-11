#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <cJSON.h>
#include <openssl/crypto.h>
#include <zlib.h>

#include "digest.h"

static void to_hex(const unsigned char *bytes, size_t len, char *out) {
    static const char hex[] = "0123456789abcdef";
    for (size_t i = 0; i < len; i++) {
        out[2 * i] = hex[bytes[i] >> 4];
        out[2 * i + 1] = hex[bytes[i] & 0x0F];
    }
    out[2 * len] = '\0';
}

/* Run-time versions: what is actually loaded, not what the headers said. */
static void print_versions(void) {
    printf("zlib %s, %s, cJSON %s\n", zlibVersion(), OpenSSL_version(OPENSSL_VERSION),
           cJSON_Version());
}

static int run_table(int n, char **paths) {
    int status = EXIT_SUCCESS;
    print_versions();
    printf("%-10s %-8s %-10s %-64s %s\n", "size", "crc32", "deflated", "sha256", "name");
    for (int i = 0; i < n; i++) {
        struct file_digest d;
        if (digest_file(paths[i], &d) != 0) {
            status = EXIT_FAILURE;
            continue;
        }
        char sha[2 * DIGEST_SHA256_LEN + 1];
        to_hex(d.sha256, sizeof d.sha256, sha);
        printf("%-10" PRIu64 " %08" PRIx32 " %-10" PRIu64 " %s %s\n", d.size, d.crc32, d.deflated,
               sha, paths[i]);
    }
    return status;
}

/* cJSON stores numbers as double: exact up to 2^53, plenty for file sizes. */
static cJSON *file_to_json(const char *path, const struct file_digest *d) {
    char crc[9];
    char sha[2 * DIGEST_SHA256_LEN + 1];
    snprintf(crc, sizeof crc, "%08" PRIx32, d->crc32);
    to_hex(d->sha256, sizeof d->sha256, sha);

    cJSON *o = cJSON_CreateObject();
    if (o == NULL || cJSON_AddStringToObject(o, "name", path) == NULL ||
        cJSON_AddNumberToObject(o, "size", (double)d->size) == NULL ||
        cJSON_AddStringToObject(o, "crc32", crc) == NULL ||
        cJSON_AddStringToObject(o, "sha256", sha) == NULL ||
        cJSON_AddNumberToObject(o, "deflated", (double)d->deflated) == NULL) {
        cJSON_Delete(o); /* accepts NULL */
        return NULL;
    }
    return o;
}

static int run_json(int n, char **paths) {
    int status = EXIT_SUCCESS;
    cJSON *root = cJSON_CreateObject();
    cJSON *versions = cJSON_AddObjectToObject(root, "versions");
    cJSON *files = cJSON_AddArrayToObject(root, "files");
    if (root == NULL || versions == NULL || files == NULL ||
        cJSON_AddStringToObject(versions, "zlib", zlibVersion()) == NULL ||
        cJSON_AddStringToObject(versions, "openssl", OpenSSL_version(OPENSSL_VERSION)) == NULL ||
        cJSON_AddStringToObject(versions, "cjson", cJSON_Version()) == NULL) {
        fprintf(stderr, "digest: out of memory\n");
        cJSON_Delete(root);
        return EXIT_FAILURE;
    }

    for (int i = 0; i < n; i++) {
        struct file_digest d;
        if (digest_file(paths[i], &d) != 0) {
            status = EXIT_FAILURE;
            continue;
        }
        cJSON *o = file_to_json(paths[i], &d);
        if (o == NULL || !cJSON_AddItemToArray(files, o)) {
            cJSON_Delete(o);
            fprintf(stderr, "digest: out of memory\n");
            status = EXIT_FAILURE;
            break;
        }
    }

    char *text = cJSON_Print(root);
    if (text != NULL) {
        puts(text);
        cJSON_free(text);
    } else {
        status = EXIT_FAILURE;
    }
    cJSON_Delete(root); /* frees the whole tree */
    return status;
}

int main(int argc, char *argv[]) {
    if (argc >= 3 && strcmp(argv[1], "--json") == 0) {
        return run_json(argc - 2, argv + 2);
    }
    if (argc >= 2 && argv[1][0] != '-') {
        return run_table(argc - 1, argv + 1);
    }
    fprintf(stderr, "usage: digest [--json] <file>...\n");
    return EXIT_FAILURE;
}

/* getline() is POSIX: request it before any header is included. */
#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

#include "strmap.h"

static int by_count_then_key(const void *a, const void *b) {
    const struct strmap_entry *x = a;
    const struct strmap_entry *y = b;
    if (x->count != y->count) {
        return x->count < y->count ? 1 : -1; /* descending */
    }
    return strcmp(x->key, y->key);
}

/* Lowercases the letters of line in place and adds every word to the map.
 * Returns the number of words, or -1 on OOM. */
static long count_words(struct strmap *m, char *line) {
    long words = 0;
    char *p = line;

    while (*p != '\0') {
        while (*p != '\0' && !isalpha((unsigned char)*p)) {
            p++;
        }
        char *start = p;
        while (isalpha((unsigned char)*p)) {
            *p = (char)tolower((unsigned char)*p);
            p++;
        }
        if (p == start) {
            break;
        }
        char saved = *p; /* terminate the word temporarily */
        *p = '\0';
        int rc = strmap_increment(m, start);
        *p = saved;
        if (rc != 0) {
            return -1;
        }
        words++;
    }
    return words;
}

int main(int argc, char *argv[]) {
    size_t top = 10;
    if (argc == 3 && strcmp(argv[1], "-n") == 0) {
        top = strtoul(argv[2], NULL, 10);
    } else if (argc != 1) {
        fprintf(stderr, "usage: wordfreq [-n N] < text\n");
        return EXIT_FAILURE;
    }

    struct strmap *m = strmap_new();
    if (m == NULL) {
        fprintf(stderr, "wordfreq: out of memory\n");
        return EXIT_FAILURE;
    }

    int status = EXIT_SUCCESS;
    char *line = NULL;
    size_t cap = 0;
    long total = 0;

    while (getline(&line, &cap, stdin) != -1) {
        long n = count_words(m, line);
        if (n < 0) {
            fprintf(stderr, "wordfreq: out of memory\n");
            status = EXIT_FAILURE;
            goto out;
        }
        total += n;
    }

    size_t unique = strmap_size(m);
    struct strmap_entry *entries = strmap_entries(m);
    if (unique > 0 && entries == NULL) {
        fprintf(stderr, "wordfreq: out of memory\n");
        status = EXIT_FAILURE;
        goto out;
    }

    if (unique > 0) { /* qsort(NULL, 0, ...) is still undefined behavior */
        qsort(entries, unique, sizeof *entries, by_count_then_key);
    }
    for (size_t i = 0; i < unique && i < top; i++) {
        printf("%6zu %s\n", entries[i].count, entries[i].key);
    }
    printf("total words: %ld, unique: %zu\n", total, unique);
    free(entries); /* the array is ours; the keys belong to the map */

out:
    free(line);
    strmap_free(m);
    return status;
}

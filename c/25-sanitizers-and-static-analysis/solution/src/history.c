/* Fixed: realloc may move the array, so a pointer into it becomes dangling.
 * Remember an index instead (or read the value right away). Also: strtol
 * instead of atoi, so bad numbers are reported. */
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

struct history {
    int *values;
    size_t len, cap;
};

static int push(struct history *h, int v) {
    if (h->len == h->cap) {
        size_t cap = h->cap ? h->cap * 2 : 2;
        int *p = realloc(h->values, cap * sizeof *p);
        if (p == NULL) {
            return -1;
        }
        h->values = p;
        h->cap = cap;
    }
    h->values[h->len++] = v;
    return 0;
}

static int parse_int(const char *s, int *out) {
    char *end;
    errno = 0;
    long v = strtol(s, &end, 10);
    if (errno != 0 || end == s || *end != '\0' || v < INT_MIN || v > INT_MAX) {
        fprintf(stderr, "history: not a number: %s\n", s);
        return -1;
    }
    *out = (int)v;
    return 0;
}

int main(int argc, char *argv[]) {
    struct history h = {NULL, 0, 0};
    for (int i = 1; i < argc; i++) {
        int v;
        if (parse_int(argv[i], &v) != 0 || push(&h, v) != 0) {
            free(h.values);
            return EXIT_FAILURE;
        }
    }
    if (h.len == 0) {
        fprintf(stderr, "usage: history N...\n");
        return EXIT_FAILURE;
    }
    const size_t first = 0; /* an index stays valid when the array moves */
    printf("first value: %d, last value: %d, count: %zu\n", h.values[first], h.values[h.len - 1], h.len);
    free(h.values);
    return 0;
}

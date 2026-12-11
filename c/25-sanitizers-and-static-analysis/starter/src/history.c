/* Bug class: use after free.                  Tool: AddressSanitizer, valgrind
 * Keeps a growing history of values and reports the first one:
 *   ./history 5 7 9    ->  first value: 5, last value: 9, count: 3 */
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

int main(int argc, char *argv[]) {
    struct history h = {NULL, 0, 0};
    if (argc < 2 || push(&h, atoi(argv[1])) != 0) {
        return EXIT_FAILURE;
    }
    const int *first = &h.values[0]; /* remember where the first value is */
    for (int i = 2; i < argc; i++) {
        if (push(&h, atoi(argv[i])) != 0) {
            free(h.values);
            return EXIT_FAILURE;
        }
    }
    printf("first value: %d, last value: %d, count: %zu\n", *first, h.values[h.len - 1], h.len);
    free(h.values);
    return 0;
}

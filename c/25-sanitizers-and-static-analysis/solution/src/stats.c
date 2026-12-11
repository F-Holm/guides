/* Fixed: signed overflow is undefined behavior.
 *  - The hash uses unsigned arithmetic, which wraps around by definition.
 *  - The sum uses long long and checks each step, and the input is parsed
 *    with strtol, so out-of-range numbers are reported. */
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

static unsigned hash(const char *s) {
    unsigned h = 0;
    while (*s != '\0') {
        h = h * 31u + (unsigned char)*s++; /* unsigned: wraps modulo 2^32, well defined */
    }
    return h;
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "usage: stats N...\n");
        return EXIT_FAILURE;
    }
    long long sum = 0;
    unsigned h = 0;
    for (int i = 1; i < argc; i++) {
        char *end;
        errno = 0;
        long v = strtol(argv[i], &end, 10);
        if (errno != 0 || end == argv[i] || *end != '\0' || v < INT_MIN || v > INT_MAX) {
            fprintf(stderr, "stats: not an int: %s\n", argv[i]);
            return EXIT_FAILURE;
        }
        sum += v; /* at most INT_MAX * (argc - 1): cannot overflow long long here */
        h ^= hash(argv[i]);
    }
    printf("sum %lld, mean %.2f, hash %#x\n", sum, (double)sum / (argc - 1), h);
    return 0;
}

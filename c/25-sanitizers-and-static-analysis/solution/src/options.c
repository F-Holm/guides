/* Fixed: the struct had no defaults, so options that were not given held
 * whatever was on the stack. It is now initialized; -n is validated. */
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct options {
    int verbose;
    int count;
};

int parse_options(int argc, char *argv[], struct options *o);

int main(int argc, char *argv[]) {
    struct options o = {.verbose = 0, .count = 1}; /* the defaults */
    if (parse_options(argc, argv, &o) != 0) {
        fprintf(stderr, "usage: options [-v] [-n COUNT]\n");
        return EXIT_FAILURE;
    }
    if (o.verbose) {
        printf("verbose, ");
    }
    printf("%d repetitions\n", o.count);
    return 0;
}

int parse_options(int argc, char *argv[], struct options *o) {
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-v") == 0) {
            o->verbose = 1;
        } else if (strcmp(argv[i], "-n") == 0 && i + 1 < argc) {
            char *end;
            errno = 0;
            long n = strtol(argv[++i], &end, 10);
            if (errno != 0 || *end != '\0' || n < 0 || n > INT_MAX) {
                return -1;
            }
            o->count = (int)n;
        } else {
            return -1;
        }
    }
    return 0;
}

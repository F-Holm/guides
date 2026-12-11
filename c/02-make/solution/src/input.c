#include "input.h"

#include <stdlib.h>

size_t read_numbers(FILE *in, double *out, size_t max) {
    size_t n = 0;
    char token[64];

    /* %63s reads one whitespace-delimited token and never overflows `token`. */
    while (n < max && fscanf(in, "%63s", token) == 1) {
        char *end;
        double value = strtod(token, &end);
        if (end != token && *end == '\0') {
            out[n++] = value;
        }
    }
    return n;
}

#include <stdio.h>
#include <stdlib.h>

#include "input.h"
#include "stats.h"

#define MAX_NUMBERS 1024

int main(void) {
    static double values[MAX_NUMBERS];
    size_t n = read_numbers(stdin, values, MAX_NUMBERS);

    if (n == 0) {
        fprintf(stderr, "no input\n");
        return EXIT_FAILURE;
    }

    printf("count:  %zu\n", n);
    printf("min:    %.2f\n", stats_min(values, n));
    printf("max:    %.2f\n", stats_max(values, n));
    printf("mean:   %.2f\n", stats_mean(values, n));
    printf("stddev: %.2f\n", stats_stddev(values, n));
    return EXIT_SUCCESS;
}

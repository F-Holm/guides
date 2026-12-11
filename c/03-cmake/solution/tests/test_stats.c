/* fmemopen() is POSIX, not ISO C: ask the headers to declare it. */
#define _POSIX_C_SOURCE 200809L

/* Release builds define NDEBUG, which turns every assert() into nothing.
 * Tests must always check, so force asserts on before including <assert.h>. */
#undef NDEBUG

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "input.h"
#include "stats.h"

static int nearly_equal(double a, double b) {
    return fabs(a - b) < 1e-9;
}

static void test_stats(void) {
    const double v[] = {2, 4, 4, 4, 5, 5, 7, 9};
    size_t n = sizeof v / sizeof v[0];

    assert(nearly_equal(stats_mean(v, n), 5.0));
    assert(nearly_equal(stats_stddev(v, n), 2.0));
    assert(nearly_equal(stats_min(v, n), 2.0));
    assert(nearly_equal(stats_max(v, n), 9.0));
}

static void test_read_numbers_skips_invalid_tokens(void) {
    char text[] = "1.5 foo -2\n3e2 4x";
    FILE *in = fmemopen(text, strlen(text), "r");
    assert(in != NULL);

    double out[8];
    size_t n = read_numbers(in, out, 8);
    fclose(in);

    assert(n == 3);
    assert(nearly_equal(out[0], 1.5));
    assert(nearly_equal(out[1], -2.0));
    assert(nearly_equal(out[2], 300.0));
}

static void test_read_numbers_respects_max(void) {
    char text[] = "1 2 3 4 5";
    FILE *in = fmemopen(text, strlen(text), "r");
    assert(in != NULL);

    double out[2];
    assert(read_numbers(in, out, 2) == 2);
    fclose(in);
}

int main(void) {
    test_stats();
    test_read_numbers_skips_invalid_tokens();
    test_read_numbers_respects_max();
    puts("all tests passed");
    return 0;
}

#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "intops.h"

enum { EXIT_PARSE = 1, EXIT_RANGE = 2 };

static void usage(void) {
    fprintf(stderr,
            "usage: bits show <n>\n"
            "       bits add|sub|mul <a> <b>\n"
            "       bits shl <n> <k>\n");
}

/* Parses a whole string as int64_t (decimal, 0x hex or 0 octal). */
static int parse_i64(const char *s, int64_t *out) {
    char *end;
    errno = 0;
    long long v = strtoll(s, &end, 0);

    if (end == s) {
        fprintf(stderr, "bits: '%s' is not a number\n", s);
        return -1;
    }
    if (*end != '\0') {
        fprintf(stderr, "bits: trailing characters in '%s'\n", s);
        return -1;
    }
    if (errno == ERANGE) {
        fprintf(stderr, "bits: '%s' is out of range for int64\n", s);
        return -1;
    }
    *out = (int64_t)v;
    return 0;
}

static void show(int64_t n) {
    uint64_t bits = (uint64_t)n; /* well defined: conversion to unsigned is modulo 2^64 */
    char bin[67];
    to_binary(bits, bin);

    printf("dec:     %" PRId64 "\n", n);
    printf("hex:     0x%" PRIx64 "\n", bits);
    printf("oct:     %#" PRIo64 "\n", bits);
    printf("bin:     %s\n", bin);
    printf("popcnt:  %d\n", popcount64(bits));

    printf("fits:   ");
    if (n >= INT8_MIN && n <= INT8_MAX) {
        printf(" int8");
    }
    if (n >= INT16_MIN && n <= INT16_MAX) {
        printf(" int16");
    }
    if (n >= INT32_MIN && n <= INT32_MAX) {
        printf(" int32");
    }
    printf(" int64\n");
}

static int arith(char op, int64_t a, int64_t b) {
    int64_t r = 0;
    bool ok;

    switch (op) {
    case '+':
        ok = add_checked(a, b, &r);
        break;
    case '-':
        ok = sub_checked(a, b, &r);
        break;
    case '*':
        ok = mul_checked(a, b, &r);
        break;
    default:
        return EXIT_PARSE;
    }

    if (!ok) {
        fprintf(stderr, "overflow\n");
        return EXIT_RANGE;
    }
    printf("%" PRId64 "\n", r);
    return EXIT_SUCCESS;
}

int main(int argc, char *argv[]) {
    if (argc < 3) {
        usage();
        return EXIT_PARSE;
    }

    const char *cmd = argv[1];
    int64_t a, b;

    if (strcmp(cmd, "show") == 0 && argc == 3) {
        if (parse_i64(argv[2], &a) != 0) {
            return EXIT_PARSE;
        }
        show(a);
        return EXIT_SUCCESS;
    }

    if (argc != 4) {
        usage();
        return EXIT_PARSE;
    }
    if (parse_i64(argv[2], &a) != 0 || parse_i64(argv[3], &b) != 0) {
        return EXIT_PARSE;
    }

    if (strcmp(cmd, "add") == 0) {
        return arith('+', a, b);
    }
    if (strcmp(cmd, "sub") == 0) {
        return arith('-', a, b);
    }
    if (strcmp(cmd, "mul") == 0) {
        return arith('*', a, b);
    }
    if (strcmp(cmd, "shl") == 0) {
        if (b < 0 || b > 63) {
            fprintf(stderr, "bits: shift amount must be in 0..63\n");
            return EXIT_RANGE;
        }
        printf("%" PRIu64 "\n", (uint64_t)a << b);
        return EXIT_SUCCESS;
    }

    usage();
    return EXIT_PARSE;
}

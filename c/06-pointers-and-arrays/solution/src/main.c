#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "arrayutil.h"

#define MAX_ITEMS 256

/* --- comparators and predicates ------------------------------------------ */

static int cmp_int_asc(const void *a, const void *b) {
    int x = *(const int *)a;
    int y = *(const int *)b;
    return (x > y) - (x < y); /* x - y could overflow */
}

static int cmp_int_desc(const void *a, const void *b) {
    return cmp_int_asc(b, a);
}

static int cmp_double(const void *a, const void *b) {
    double x = *(const double *)a;
    double y = *(const double *)b;
    return (x > y) - (x < y);
}

/* Elements of a char *[] are char *, so each argument is really a char *const *. */
static int cmp_str(const void *a, const void *b) {
    return strcmp(*(char *const *)a, *(char *const *)b);
}

static bool is_even(int x) {
    return x % 2 == 0;
}

static bool is_negative(int x) {
    return x < 0;
}

static void print_ints(const char *label, const int *v, size_t n) {
    printf("%-11s", label);
    for (size_t i = 0; i < n; i++) {
        printf(" %d", v[i]);
    }
    putchar('\n');
}

/* --- subcommands ------------------------------------------------------------ */

static int run_ints(int argc, char **argv) {
    int v[MAX_ITEMS];
    size_t n = 0;

    for (int i = 0; i < argc && n < MAX_ITEMS; i++) {
        char *end;
        errno = 0;
        long x = strtol(argv[i], &end, 10);
        if (end == argv[i] || *end != '\0' || errno == ERANGE || x < INT_MIN || x > INT_MAX) {
            fprintf(stderr, "arrays: invalid integer '%s'\n", argv[i]);
            return 1;
        }
        v[n++] = (int)x;
    }

    reverse_ints(v, v + n);
    print_ints("reversed:", v, n);
    gsort(v, n, sizeof v[0], cmp_int_asc);
    print_ints("ascending:", v, n);
    gsort(v, n, sizeof v[0], cmp_int_desc);
    print_ints("descending:", v, n);
    printf("%-11s %zu\n", "even:", count_if(v, n, is_even));
    printf("%-11s %zu\n", "negative:", count_if(v, n, is_negative));
    return 0;
}

static int run_words(int argc, char **argv) {
    size_t n = (size_t)argc;

    /* argv is already an array of char *: sort the pointers, not the strings. */
    gsort(argv, n, sizeof argv[0], cmp_str);

    printf("%-11s", "sorted:");
    for (size_t i = 0; i < n; i++) {
        printf(" %s", argv[i]);
    }
    putchar('\n');

    const char *key = "apple";
    char **found = gfind(&key, argv, n, sizeof argv[0], cmp_str);
    if (found != NULL) {
        printf("\"%s\" found at index %td\n", key, found - argv);
    } else {
        printf("\"%s\" not found\n", key);
    }
    return 0;
}

static void print_matrix(const int *m, size_t rows, size_t cols) {
    for (size_t r = 0; r < rows; r++) {
        for (size_t c = 0; c < cols; c++) {
            printf(c == 0 ? "%d" : " %d", m[r * cols + c]);
        }
        putchar('\n');
    }
}

static int run_matrix(int argc, char **argv) {
    (void)argc;
    (void)argv;

    const int m[2][3] = {{1, 2, 3}, {4, 5, 6}};
    int t[3][2];

    transpose(&m[0][0], &t[0][0], 2, 3);
    print_matrix(&m[0][0], 2, 3);
    puts("transposed:");
    print_matrix(&t[0][0], 3, 2);
    return 0;
}

static int run_selftest(int argc, char **argv) {
    (void)argc;
    (void)argv;

    static int ia[MAX_ITEMS], ib[MAX_ITEMS];
    static double da[MAX_ITEMS], db[MAX_ITEMS];
    srand(12345);

    for (size_t n = 0; n <= MAX_ITEMS; n += (n < 10 ? 1 : 37)) {
        for (size_t i = 0; i < n; i++) {
            ia[i] = ib[i] = rand() % 100 - 50; /* small range: many duplicates */
            da[i] = db[i] = (double)rand() / RAND_MAX;
        }
        gsort(ia, n, sizeof ia[0], cmp_int_asc);
        qsort(ib, n, sizeof ib[0], cmp_int_asc);
        gsort(da, n, sizeof da[0], cmp_double);
        qsort(db, n, sizeof db[0], cmp_double);

        if (memcmp(ia, ib, n * sizeof ia[0]) != 0 || memcmp(da, db, n * sizeof da[0]) != 0) {
            fprintf(stderr, "selftest: mismatch for n = %zu\n", n);
            return 1;
        }
    }
    puts("selftest: OK");
    return 0;
}

/* --- dispatch ----------------------------------------------------------------- */

struct command {
    const char *name;
    int (*run)(int argc, char **argv);
};

static const struct command commands[] = {
    {"ints", run_ints},
    {"words", run_words},
    {"matrix", run_matrix},
    {"selftest", run_selftest},
};

int main(int argc, char **argv) {
    if (argc >= 2) {
        for (size_t i = 0; i < sizeof commands / sizeof commands[0]; i++) {
            if (strcmp(argv[1], commands[i].name) == 0) {
                return commands[i].run(argc - 2, argv + 2);
            }
        }
    }
    fprintf(stderr, "usage: arrays ints <n>... | words <w>... | matrix | selftest\n");
    return 1;
}

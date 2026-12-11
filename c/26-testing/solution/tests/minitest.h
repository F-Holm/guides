/* minitest: a minimal unit-test framework in one header.
 *
 *   TEST(name) { CHECK(x > 0); CHECK_INT_EQ(f(2), 4); CHECK_STR_EQ(s, "ok"); REQUIRE(p != NULL); }
 *   static const struct mt_test tests[] = { MT_ENTRY(name), ... };
 *   int main(int argc, char **argv) { return MT_RUN(tests, argc, argv); }
 *
 * The runner prints TAP (Test Anything Protocol) on stdout, so `prove` and CI
 * systems can read it:
 *   ./test_x              run every test
 *   ./test_x NAME...      run only the named tests (CTest runs one per process)
 *   ./test_x --list       print the test names
 * Exit status: 0 if every selected test passed, 1 otherwise. */
#ifndef MINITEST_H
#define MINITEST_H

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

struct mt_test {
    const char *name;
    void (*fn)(void);
};

/* State of the running test. Header-only: one copy per test executable. */
static int mt_failed_checks;

#define TEST(name) static void name(void)
#define MT_ENTRY(name) {#name, name}
#define MT_RUN(tests, argc, argv) mt_run((tests), sizeof(tests) / sizeof((tests)[0]), (argc), (argv))

/* Records a failed check as a TAP diagnostic line ("# ..."). Returns ok. */
static int mt_report(int ok, const char *file, int line, const char *fmt, ...) {
    if (!ok) {
        mt_failed_checks++;
        va_list ap;
        va_start(ap, fmt);
        printf("    # %s:%d: ", file, line);
        vprintf(fmt, ap);
        putchar('\n');
        va_end(ap);
    }
    return ok;
}

/* CHECK records a failure and continues; REQUIRE also ends the current test. */
#define CHECK(cond) mt_report(!!(cond), __FILE__, __LINE__, "CHECK(%s) failed", #cond)

#define REQUIRE(cond)                                                                              \
    do {                                                                                           \
        if (!CHECK(cond)) {                                                                        \
            return;                                                                                \
        }                                                                                          \
    } while (0)

/* Each argument is evaluated exactly once, and both values are shown on failure. */
#define CHECK_INT_EQ(actual, expected)                                                             \
    do {                                                                                           \
        long long mt_a_ = (long long)(actual), mt_e_ = (long long)(expected);                      \
        mt_report(mt_a_ == mt_e_, __FILE__, __LINE__, "%s == %s: got %lld, expected %lld",          \
                  #actual, #expected, mt_a_, mt_e_);                                               \
    } while (0)

#define CHECK_STR_EQ(actual, expected)                                                             \
    do {                                                                                           \
        const char *mt_a_ = (actual), *mt_e_ = (expected);                                         \
        int mt_ok_ = mt_a_ != NULL && mt_e_ != NULL && strcmp(mt_a_, mt_e_) == 0;                  \
        mt_report(mt_ok_, __FILE__, __LINE__, "%s == %s: got \"%s\", expected \"%s\"", #actual,    \
                  #expected, mt_a_ ? mt_a_ : "(null)", mt_e_ ? mt_e_ : "(null)");                  \
    } while (0)

static int mt_selected(const char *name, int argc, char **argv) {
    if (argc < 2) {
        return 1;
    }
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], name) == 0) {
            return 1;
        }
    }
    return 0;
}

static int mt_run(const struct mt_test *tests, size_t n, int argc, char **argv) {
    if (argc == 2 && strcmp(argv[1], "--list") == 0) {
        for (size_t i = 0; i < n; i++) {
            puts(tests[i].name);
        }
        return 0;
    }
    size_t selected = 0;
    for (size_t i = 0; i < n; i++) {
        selected += (size_t)mt_selected(tests[i].name, argc, argv);
    }
    if (selected == 0) {
        fprintf(stderr, "minitest: no test matches\n");
        return 1;
    }

    printf("TAP version 13\n1..%zu\n", selected);
    size_t number = 0, failed = 0;
    for (size_t i = 0; i < n; i++) {
        if (!mt_selected(tests[i].name, argc, argv)) {
            continue;
        }
        mt_failed_checks = 0;
        tests[i].fn();
        number++;
        printf("%s %zu - %s\n", mt_failed_checks ? "not ok" : "ok", number, tests[i].name);
        failed += mt_failed_checks != 0;
        fflush(stdout); /* keep output in order if a later test crashes */
    }
    if (failed) {
        printf("# %zu of %zu tests failed\n", failed, selected);
    }
    return failed ? 1 : 0;
}

#endif /* MINITEST_H */

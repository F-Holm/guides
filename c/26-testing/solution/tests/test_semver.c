/* Unit tests for the semver library. */
#undef NDEBUG /* asserts in the code under test must stay active, even in Release builds */
#include <limits.h>
#include <stdio.h>
#include <string.h>

#include "minitest.h"
#include "semver.h"

/* --- parsing ------------------------------------------------------------- */

TEST(parse_core) {
    struct semver v;
    REQUIRE(semver_parse("1.22.333", &v) == SEMVER_OK);
    CHECK_INT_EQ(v.major, 1);
    CHECK_INT_EQ(v.minor, 22);
    CHECK_INT_EQ(v.patch, 333);
    CHECK_STR_EQ(v.pre, "");
    CHECK_STR_EQ(v.build, "");
}

TEST(parse_prerelease_and_build) {
    struct semver v;
    REQUIRE(semver_parse("1.0.0-alpha.1+exp.sha.5114f85", &v) == SEMVER_OK);
    CHECK_STR_EQ(v.pre, "alpha.1");
    CHECK_STR_EQ(v.build, "exp.sha.5114f85");

    REQUIRE(semver_parse("1.0.0+20130313144700", &v) == SEMVER_OK);
    CHECK_STR_EQ(v.pre, "");
    CHECK_STR_EQ(v.build, "20130313144700");

    REQUIRE(semver_parse("1.0.0-x-y-z.--", &v) == SEMVER_OK); /* hyphens are identifier chars */
    CHECK_STR_EQ(v.pre, "x-y-z.--");
}

/* Table-driven: one row per case, so adding a case is one line. */
TEST(parse_valid_table) {
    static const char *valid[] = {
        "0.0.0", "0.0.4", "1.2.3", "10.20.30", "1.1.2-prerelease+meta", "1.1.2+meta-valid",
        "1.0.0-alpha", "1.0.0-0.3.7", "1.0.0-rc.1+build.123", "2.0.0+build.1848",
        "1.0.0-alpha0.valid", "1.0.0+0.build.1-rc.10000aaa-kk-0.1",
        "99999999999999999.999999999999999999.99999999999999999",
    };
    for (size_t i = 0; i < sizeof valid / sizeof valid[0]; i++) {
        struct semver v;
        enum semver_error e = semver_parse(valid[i], &v);
        mt_report(e == SEMVER_OK, __FILE__, __LINE__, "\"%s\" rejected: %s", valid[i], semver_strerror(e));
    }
}

TEST(parse_invalid_table) {
    static const struct {
        const char *text;
        enum semver_error expected;
    } cases[] = {
        {"", SEMVER_EMPTY},
        {"1", SEMVER_SYNTAX},
        {"1.2", SEMVER_SYNTAX},
        {"1.2.3.4", SEMVER_SYNTAX},
        {"1..3", SEMVER_EMPTY},
        {"1.2.", SEMVER_EMPTY},
        {"v1.2.3", SEMVER_SYNTAX},
        {"1.2.3 ", SEMVER_SYNTAX},
        {"01.2.3", SEMVER_LEADING_ZERO},
        {"1.02.3", SEMVER_LEADING_ZERO},
        {"1.2.03", SEMVER_LEADING_ZERO},
        {"1.2.3-", SEMVER_EMPTY},
        {"1.2.3+", SEMVER_EMPTY},
        {"1.2.3-alpha..1", SEMVER_EMPTY},
        {"1.2.3-alpha.01", SEMVER_LEADING_ZERO},
        {"1.2.3-alpha_beta", SEMVER_SYNTAX},
        {"1.2.3+build+again", SEMVER_SYNTAX},
        {"1.2.3-01", SEMVER_LEADING_ZERO},
        {"-1.2.3", SEMVER_EMPTY},
        {"999999999999999999999999.0.0", SEMVER_OVERFLOW},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        struct semver v;
        enum semver_error e = semver_parse(cases[i].text, &v);
        mt_report(e == cases[i].expected, __FILE__, __LINE__, "\"%s\": got %s, expected %s",
                  cases[i].text, semver_strerror(e), semver_strerror(cases[i].expected));
    }
}

TEST(parse_build_may_have_leading_zeros) {
    struct semver v;
    CHECK_INT_EQ(semver_parse("1.2.3+001", &v), SEMVER_OK);
}

TEST(parse_length_limit) {
    char text[200];
    struct semver v;
    snprintf(text, sizeof text, "1.2.3-%0*d", SEMVER_MAX_TEXT, 1); /* exactly the maximum */
    CHECK_INT_EQ(semver_parse(text, &v), SEMVER_LEADING_ZERO);    /* "000...1" is numeric */
    memset(text + 6, 'a', SEMVER_MAX_TEXT);
    text[6 + SEMVER_MAX_TEXT] = '\0';
    CHECK_INT_EQ(semver_parse(text, &v), SEMVER_OK);
    strcat(text, "a");
    CHECK_INT_EQ(semver_parse(text, &v), SEMVER_TOO_LONG);
}

TEST(parse_null) {
    struct semver v;
    CHECK_INT_EQ(semver_parse(NULL, &v), SEMVER_EMPTY);
}

/* --- comparison ------------------------------------------------------------ */

static int cmp(const char *a, const char *b) {
    struct semver va, vb;
    if (semver_parse(a, &va) != SEMVER_OK || semver_parse(b, &vb) != SEMVER_OK) {
        return 99; /* makes the calling CHECK fail visibly */
    }
    return semver_compare(&va, &vb);
}

TEST(compare_core_numbers_are_numeric) {
    CHECK_INT_EQ(cmp("1.2.3", "1.2.3"), 0);
    CHECK_INT_EQ(cmp("1.2.3", "1.2.4"), -1);
    CHECK_INT_EQ(cmp("1.10.0", "1.9.0"), 1); /* 10 > 9, although "10" < "9" as text */
    CHECK_INT_EQ(cmp("2.0.0", "1.99.99"), 1);
}

/* The precedence example from the SemVer 2.0.0 specification, section 11. */
TEST(compare_spec_example) {
    static const char *ordered[] = {
        "1.0.0-alpha", "1.0.0-alpha.1", "1.0.0-alpha.beta", "1.0.0-beta",
        "1.0.0-beta.2", "1.0.0-beta.11", "1.0.0-rc.1", "1.0.0",
    };
    size_t n = sizeof ordered / sizeof ordered[0];
    for (size_t i = 0; i < n; i++) {
        for (size_t j = 0; j < n; j++) {
            int expected = (i > j) - (i < j);
            int got = cmp(ordered[i], ordered[j]);
            mt_report(got == expected, __FILE__, __LINE__, "cmp(%s, %s) = %d, expected %d",
                      ordered[i], ordered[j], got, expected);
        }
    }
}

TEST(compare_ignores_build) {
    CHECK_INT_EQ(cmp("1.0.0+a", "1.0.0+b"), 0);
    CHECK_INT_EQ(cmp("1.0.0-rc.1+zzz", "1.0.0-rc.1"), 0);
}

TEST(compare_numeric_identifiers_by_value) {
    CHECK_INT_EQ(cmp("1.0.0-2", "1.0.0-10"), -1);
    CHECK_INT_EQ(cmp("1.0.0-99999999999999999999", "1.0.0-100000000000000000000"), -1); /* > 64 bits */
    CHECK_INT_EQ(cmp("1.0.0-1", "1.0.0-a"), -1); /* numeric < alphanumeric */
}

/* Added after mutation testing showed that no test covered it (see NOTES.md). */
TEST(compare_alphanumeric_prefix_is_smaller) {
    CHECK_INT_EQ(cmp("1.0.0-rc", "1.0.0-rc1"), -1);
    CHECK_INT_EQ(cmp("1.0.0-beta2", "1.0.0-beta"), 1);
}

/* --- formatting and bumping --------------------------------------------- */

TEST(format_round_trip) {
    static const char *texts[] = {"0.0.0", "1.2.3-rc.1", "1.2.3+b.5", "1.2.3-x.7+y"};
    for (size_t i = 0; i < sizeof texts / sizeof texts[0]; i++) {
        struct semver v;
        char out[256];
        REQUIRE(semver_parse(texts[i], &v) == SEMVER_OK);
        CHECK_INT_EQ(semver_format(&v, out, sizeof out), (long long)strlen(texts[i]));
        CHECK_STR_EQ(out, texts[i]);
    }
}

TEST(bump_parts) {
    struct semver v;
    char out[64];
    REQUIRE(semver_parse("1.2.3-rc.1+b", &v) == SEMVER_OK);
    REQUIRE(semver_bump(&v, SEMVER_PATCH) == 0);
    semver_format(&v, out, sizeof out);
    CHECK_STR_EQ(out, "1.2.4");
    REQUIRE(semver_bump(&v, SEMVER_MINOR) == 0);
    semver_format(&v, out, sizeof out);
    CHECK_STR_EQ(out, "1.3.0");
    REQUIRE(semver_bump(&v, SEMVER_MAJOR) == 0);
    semver_format(&v, out, sizeof out);
    CHECK_STR_EQ(out, "2.0.0");
}

TEST(bump_overflow_leaves_version_unchanged) {
    struct semver v = {.major = ULLONG_MAX, .minor = 7, .patch = 9};
    CHECK_INT_EQ(semver_bump(&v, SEMVER_MAJOR), -1);
    CHECK(v.major == ULLONG_MAX);
    CHECK_INT_EQ(v.minor, 7);
}

TEST(strerror_covers_every_code) {
    for (int e = SEMVER_OK; e <= SEMVER_TOO_LONG; e++) {
        CHECK(strcmp(semver_strerror((enum semver_error)e), "unknown error") != 0);
    }
    CHECK_STR_EQ(semver_strerror((enum semver_error)42), "unknown error");
}

static const struct mt_test tests[] = {
    MT_ENTRY(parse_core),
    MT_ENTRY(parse_prerelease_and_build),
    MT_ENTRY(parse_valid_table),
    MT_ENTRY(parse_invalid_table),
    MT_ENTRY(parse_build_may_have_leading_zeros),
    MT_ENTRY(parse_length_limit),
    MT_ENTRY(parse_null),
    MT_ENTRY(compare_core_numbers_are_numeric),
    MT_ENTRY(compare_spec_example),
    MT_ENTRY(compare_ignores_build),
    MT_ENTRY(compare_numeric_identifiers_by_value),
    MT_ENTRY(compare_alphanumeric_prefix_is_smaller),
    MT_ENTRY(format_round_trip),
    MT_ENTRY(bump_parts),
    MT_ENTRY(bump_overflow_leaves_version_unchanged),
    MT_ENTRY(strerror_covers_every_code),
};

int main(int argc, char *argv[]) {
    return MT_RUN(tests, argc, argv);
}

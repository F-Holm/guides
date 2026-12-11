#include "semver.h"

#include <assert.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Parses a decimal number of exactly len characters, without leading zeros. */
static enum semver_error parse_number(const char *s, size_t len, unsigned long long *out) {
    if (len == 0) {
        return SEMVER_EMPTY;
    }
    for (size_t i = 0; i < len; i++) {
        if (!isdigit((unsigned char)s[i])) {
            return SEMVER_SYNTAX;
        }
    }
    if (len > 1 && s[0] == '0') {
        return SEMVER_LEADING_ZERO;
    }
    unsigned long long v = 0;
    for (size_t i = 0; i < len; i++) {
        unsigned d = (unsigned)(s[i] - '0');
        if (v > (ULLONG_MAX - d) / 10) {
            return SEMVER_OVERFLOW;
        }
        v = v * 10 + d;
    }
    *out = v;
    return SEMVER_OK;
}

static int is_ident_char(char c) {
    return isalnum((unsigned char)c) || c == '-';
}

static int all_digits(const char *s, size_t len) {
    for (size_t i = 0; i < len; i++) {
        if (!isdigit((unsigned char)s[i])) {
            return 0;
        }
    }
    return 1;
}

/* Validates dot-separated identifiers and copies them to out.
 * Numeric identifiers may not have leading zeros in prereleases. */
static enum semver_error parse_identifiers(const char *s, size_t len, int numeric_rules, char *out) {
    if (len == 0) {
        return SEMVER_EMPTY;
    }
    if (len > SEMVER_MAX_TEXT) {
        return SEMVER_TOO_LONG;
    }
    size_t start = 0;
    for (size_t i = 0; i <= len; i++) {
        if (i < len && s[i] != '.') {
            if (!is_ident_char(s[i])) {
                return SEMVER_SYNTAX;
            }
            continue;
        }
        size_t n = i - start; /* one identifier: s[start, i) */
        if (n == 0) {
            return SEMVER_EMPTY;
        }
        if (numeric_rules && n > 1 && s[start] == '0' && all_digits(s + start, n)) {
            return SEMVER_LEADING_ZERO;
        }
        start = i + 1;
    }
    memcpy(out, s, len);
    out[len] = '\0';
    return SEMVER_OK;
}

enum semver_error semver_parse(const char *text, struct semver *v) {
    if (text == NULL || *text == '\0') {
        return SEMVER_EMPTY;
    }
    size_t core_len = strcspn(text, "-+");
    const char *rest = text + core_len;

    /* MAJOR.MINOR.PATCH */
    unsigned long long *parts[3] = {&v->major, &v->minor, &v->patch};
    const char *p = text;
    for (int i = 0; i < 3; i++) {
        size_t n = strcspn(p, ".-+"); /* stops at the end of the core at the latest */
        enum semver_error e = parse_number(p, n, parts[i]);
        if (e != SEMVER_OK) {
            return e;
        }
        p += n;
        if (i < 2) {
            if (*p != '.') {
                return SEMVER_SYNTAX; /* fewer than three parts */
            }
            p++;
        }
    }
    if (p != rest) {
        return SEMVER_SYNTAX; /* more than three parts: "1.2.3.4" */
    }

    v->pre[0] = '\0';
    v->build[0] = '\0';
    if (*rest == '-') {
        rest++;
        size_t n = strcspn(rest, "+");
        enum semver_error e = parse_identifiers(rest, n, 1, v->pre);
        if (e != SEMVER_OK) {
            return e;
        }
        rest += n;
    }
    if (*rest == '+') {
        rest++;
        enum semver_error e = parse_identifiers(rest, strlen(rest), 0, v->build);
        if (e != SEMVER_OK) {
            return e;
        }
        rest += strlen(rest);
    }
    assert(*rest == '\0'); /* everything was consumed: strcspn stopped only at '-' or '+' */
    return SEMVER_OK;
}

const char *semver_strerror(enum semver_error e) {
    switch (e) {
    case SEMVER_OK: return "ok";
    case SEMVER_EMPTY: return "empty version or empty part";
    case SEMVER_SYNTAX: return "syntax error";
    case SEMVER_LEADING_ZERO: return "number with a leading zero";
    case SEMVER_OVERFLOW: return "number too large";
    case SEMVER_TOO_LONG: return "prerelease or build metadata too long";
    }
    return "unknown error";
}

static int cmp_ull(unsigned long long a, unsigned long long b) {
    return (a > b) - (a < b);
}

/* Compares one prerelease identifier of length an with one of length bn. */
static int compare_identifier(const char *a, size_t an, const char *b, size_t bn) {
    int a_num = all_digits(a, an);
    int b_num = all_digits(b, bn);
    if (a_num && b_num) {
        /* no leading zeros (the parser guarantees it): longer means larger */
        if (an != bn) {
            return an < bn ? -1 : 1;
        }
        int c = memcmp(a, b, an);
        return (c > 0) - (c < 0);
    }
    if (a_num != b_num) {
        return a_num ? -1 : 1; /* numeric identifiers sort before alphanumeric ones */
    }
    size_t n = an < bn ? an : bn;
    int c = memcmp(a, b, n); /* ASCII order */
    if (c != 0) {
        return (c > 0) - (c < 0);
    }
    return cmp_ull(an, bn);
}

static int compare_prerelease(const char *a, const char *b) {
    if (*a == '\0' || *b == '\0') {
        /* a version without prerelease has higher precedence: 1.0.0-rc.1 < 1.0.0 */
        return (*a == '\0') - (*b == '\0');
    }
    for (;;) {
        size_t an = strcspn(a, ".");
        size_t bn = strcspn(b, ".");
        int c = compare_identifier(a, an, b, bn);
        if (c != 0) {
            return c;
        }
        a += an;
        b += bn;
        if (*a == '\0' || *b == '\0') {
            /* all shared identifiers equal: the longer list is larger */
            return (*a != '\0') - (*b != '\0');
        }
        a++;
        b++;
    }
}

int semver_compare(const struct semver *a, const struct semver *b) {
    int c = cmp_ull(a->major, b->major);
    if (c == 0) {
        c = cmp_ull(a->minor, b->minor);
    }
    if (c == 0) {
        c = cmp_ull(a->patch, b->patch);
    }
    if (c == 0) {
        c = compare_prerelease(a->pre, b->pre);
    }
    return c;
}

int semver_format(const struct semver *v, char *out, size_t size) {
    return snprintf(out, size, "%llu.%llu.%llu%s%s%s%s", v->major, v->minor, v->patch,
                    v->pre[0] ? "-" : "", v->pre, v->build[0] ? "+" : "", v->build);
}

int semver_bump(struct semver *v, enum semver_part part) {
    unsigned long long *target = part == SEMVER_MAJOR   ? &v->major
                            : part == SEMVER_MINOR ? &v->minor
                                                   : &v->patch;
    if (*target == ULLONG_MAX) {
        return -1;
    }
    (*target)++;
    if (part == SEMVER_MAJOR) {
        v->minor = 0;
    }
    if (part != SEMVER_PATCH) {
        v->patch = 0;
    }
    v->pre[0] = '\0';
    v->build[0] = '\0';
    return 0;
}

#ifndef SEMVER_H
#define SEMVER_H

#include <stddef.h>

/* Semantic Versioning 2.0.0 (https://semver.org): MAJOR.MINOR.PATCH[-PRERELEASE][+BUILD] */

#define SEMVER_MAX_TEXT 64 /* prerelease and build metadata, without the '-' / '+' */

struct semver {
    unsigned long long major, minor, patch;
    char pre[SEMVER_MAX_TEXT + 1];   /* "" if none, e.g. "alpha.1" */
    char build[SEMVER_MAX_TEXT + 1]; /* "" if none, e.g. "exp.sha.5114f85" */
};

enum semver_error {
    SEMVER_OK = 0,
    SEMVER_EMPTY,          /* empty string, or an empty part ("1..2", "1.2.3-") */
    SEMVER_SYNTAX,         /* wrong number of parts, or an unexpected character */
    SEMVER_LEADING_ZERO,   /* "01.2.3", or a numeric prerelease identifier like "alpha.01" */
    SEMVER_OVERFLOW,       /* a number does not fit in unsigned long long */
    SEMVER_TOO_LONG,       /* prerelease or build longer than SEMVER_MAX_TEXT */
};

enum semver_part { SEMVER_MAJOR, SEMVER_MINOR, SEMVER_PATCH };

/* Parses text (the whole string must be a version). On error, *v is unspecified. */
enum semver_error semver_parse(const char *text, struct semver *v);

/* A human-readable message for an error code. */
const char *semver_strerror(enum semver_error e);

/* <0, 0 or >0, following SemVer precedence. Build metadata is ignored. */
int semver_compare(const struct semver *a, const struct semver *b);

/* Writes the canonical text form; returns what snprintf returns. */
int semver_format(const struct semver *v, char *out, size_t size);

/* Increments one part, resets the lower ones, and clears prerelease and build:
 * 1.2.3-rc.1 + MINOR -> 1.3.0. Returns -1 on overflow (v unchanged). */
int semver_bump(struct semver *v, enum semver_part part);

#endif /* SEMVER_H */

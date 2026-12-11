#include "config.h"

#include <ctype.h>
#include <string.h>

#include "strutil.h"

/* Decodes a quoted value starting just after the opening quote.
 * Writes the decoded text to out and returns a pointer just past the closing
 * quote, or NULL if there is none. */
static const char *decode_quoted(const char *p, char *out, size_t out_size, int *truncated) {
    size_t n = 0;
    *truncated = 0;

    for (; *p != '\0' && *p != '"'; p++) {
        char c = *p;
        if (c == '\\' && (p[1] == '"' || p[1] == '\\')) {
            c = *++p;
        }
        if (n + 1 < out_size) {
            out[n++] = c;
        } else {
            *truncated = 1;
        }
    }
    if (out_size > 0) {
        out[n] = '\0';
    }
    return *p == '"' ? p + 1 : NULL;
}

enum parse_status parse_line(const char *line, char *key, size_t key_size, char *value,
                             size_t value_size) {
    char buf[CONFIG_MAX_LINE];
    if (str_copy(buf, sizeof buf, line) >= sizeof buf) {
        return PARSE_TOO_LONG;
    }
    buf[strcspn(buf, "\r\n")] = '\0';

    char *p = str_trim(buf);
    if (*p == '\0' || *p == '#') {
        return PARSE_EMPTY;
    }

    /* The key ends at '='; a '#' first means the '=' (if any) is in a comment. */
    size_t key_len = strcspn(p, "=#");
    if (p[key_len] != '=') {
        return PARSE_NO_EQUALS;
    }
    p[key_len] = '\0';
    char *k = str_trim(p);
    if (!str_is_identifier(k)) {
        return PARSE_BAD_KEY;
    }
    if (str_copy(key, key_size, k) >= key_size) {
        return PARSE_TOO_LONG;
    }

    char *v = p + key_len + 1;
    while (isspace((unsigned char)*v)) {
        v++;
    }

    if (*v == '"') {
        int truncated;
        const char *rest = decode_quoted(v + 1, value, value_size, &truncated);
        if (rest == NULL) {
            return PARSE_UNTERMINATED_QUOTE;
        }
        rest += strspn(rest, " \t");
        if (*rest != '\0' && *rest != '#') {
            return PARSE_TRAILING_GARBAGE;
        }
        return truncated ? PARSE_TOO_LONG : PARSE_OK;
    }

    v[strcspn(v, "#")] = '\0';
    v = str_trim(v);
    return str_copy(value, value_size, v) >= value_size ? PARSE_TOO_LONG : PARSE_OK;
}

const char *parse_status_str(enum parse_status status) {
    switch (status) {
    case PARSE_OK:
        return "ok";
    case PARSE_EMPTY:
        return "empty line";
    case PARSE_NO_EQUALS:
        return "missing '='";
    case PARSE_BAD_KEY:
        return "invalid key";
    case PARSE_UNTERMINATED_QUOTE:
        return "unterminated quote";
    case PARSE_TRAILING_GARBAGE:
        return "unexpected characters after value";
    case PARSE_TOO_LONG:
        return "line too long";
    }
    return "unknown error";
}

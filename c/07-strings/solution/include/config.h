#ifndef CONFIG_H
#define CONFIG_H

#include <stddef.h>

#define CONFIG_MAX_LINE 1024

enum parse_status {
    PARSE_OK,
    PARSE_EMPTY, /* blank line or comment */
    PARSE_NO_EQUALS,
    PARSE_BAD_KEY,
    PARSE_UNTERMINATED_QUOTE,
    PARSE_TRAILING_GARBAGE,
    PARSE_TOO_LONG,
};

/* Parses one "key = value" line. Does not modify `line`. */
enum parse_status parse_line(const char *line, char *key, size_t key_size, char *value,
                             size_t value_size);

/* Human-readable description of a status. */
const char *parse_status_str(enum parse_status status);

#endif /* CONFIG_H */

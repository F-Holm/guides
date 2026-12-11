#ifndef STRUTIL_H
#define STRUTIL_H

#include <stdbool.h>
#include <stddef.h>

/* Trims whitespace in place: writes a '\0' after the last non-space char and
 * returns a pointer to the first non-space char (inside s). */
char *str_trim(char *s);

/* True if s matches [A-Za-z_][A-Za-z0-9_]*. */
bool str_is_identifier(const char *s);

/* Bounded copy that always null-terminates when size > 0.
 * Returns strlen(src); a result >= size means the copy was truncated. */
size_t str_copy(char *dst, size_t size, const char *src);

#endif /* STRUTIL_H */

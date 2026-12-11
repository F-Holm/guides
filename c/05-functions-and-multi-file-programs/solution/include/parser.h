#ifndef PARSER_H
#define PARSER_H

#include <stdbool.h>

/* Evaluates an integer expression. On failure returns false and points
 * *error at a static message. */
bool parse_expression(const char *src, long *result, const char **error);

#endif /* PARSER_H */

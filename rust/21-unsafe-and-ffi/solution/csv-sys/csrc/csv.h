/* A small streaming CSV parser: the C library that Rust will call. */
#ifndef CSV_H
#define CSV_H

#include <stddef.h>

typedef enum csv_status {
    CSV_OK = 0,
    CSV_ERR_MEMORY = 1,
    CSV_ERR_QUOTE = 2,   /* a quote in the wrong place, or not closed */
    CSV_ERR_STOPPED = 3  /* a callback returned nonzero */
} csv_status;

/* Opaque: callers only hold pointers. */
typedef struct csv_parser csv_parser;

/* Called for each field. The data is not null-terminated, and only valid
 * during the call. Return nonzero to stop. */
typedef int (*csv_field_fn)(void *user, const char *data, size_t len);
/* Called at the end of each row. Return nonzero to stop. */
typedef int (*csv_row_fn)(void *user, size_t row);

/* Returns NULL if there is no memory. Release it with csv_free. */
csv_parser *csv_new(char separator, csv_field_fn on_field, csv_row_fn on_row, void *user);
void csv_free(csv_parser *p); /* NULL is allowed */

/* Feeds the next piece of the input; pieces may end anywhere. After an
 * error, every later call returns the same error. */
csv_status csv_feed(csv_parser *p, const char *data, size_t len);
/* Ends the input: emits the last row if it has no newline. */
csv_status csv_finish(csv_parser *p);

/* A static string: do not free it. */
const char *csv_strerror(csv_status status);

#endif

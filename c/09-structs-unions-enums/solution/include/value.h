#ifndef VALUE_H
#define VALUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

enum value_kind { VALUE_NULL, VALUE_BOOL, VALUE_NUMBER, VALUE_STRING, VALUE_LIST };

/* Opaque: create with the value_* constructors, release with value_free. */
struct value;

/* Constructors return NULL when out of memory. */
struct value *value_null(void);
struct value *value_bool(bool b);
struct value *value_number(double d);
struct value *value_string(const char *s); /* copies s */
struct value *value_list(void);

/* Appends item to list, which takes ownership of it. Returns 0, or -1 on OOM or
 * if list is not a list (then the caller still owns item). */
int value_list_push(struct value *list, struct value *item);

enum value_kind value_kind(const struct value *v);
size_t value_len(const struct value *v);                     /* 0 for non-lists */
const struct value *value_at(const struct value *v, size_t i); /* list element */

void value_print(const struct value *v, FILE *out);
bool value_equal(const struct value *a, const struct value *b);
struct value *value_clone(const struct value *v); /* deep copy, NULL on OOM */
void value_free(struct value *v);                 /* recursive, accepts NULL */

#endif /* VALUE_H */

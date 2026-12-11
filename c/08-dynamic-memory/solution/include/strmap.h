#ifndef STRMAP_H
#define STRMAP_H

#include <stddef.h>

/* Opaque: the layout is private to strmap.c. */
struct strmap;

struct strmap_entry {
    const char *key; /* owned by the map */
    size_t count;
};

/* Returns NULL if out of memory. Free with strmap_free. */
struct strmap *strmap_new(void);

/* Frees the map and every key it owns. Accepts NULL. */
void strmap_free(struct strmap *m);

/* Adds 1 to key's count (inserting a copy of key if new). Returns 0 or -1 on OOM. */
int strmap_increment(struct strmap *m, const char *key);

size_t strmap_size(const struct strmap *m);

/* Returns a new array of strmap_size(m) entries (the caller frees the array,
 * not the keys), or NULL on OOM or when the map is empty. */
struct strmap_entry *strmap_entries(const struct strmap *m);

#endif /* STRMAP_H */
